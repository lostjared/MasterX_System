#pragma once

#include "mxvm/icode.hpp"
#include <algorithm>
#include <charconv>
#include <unordered_set>

namespace mxvm::native {
    // Approximate hot regions from in-frame back edges. The difference array
    // keeps even deeply nested loops linear in the number of instructions.
    // These weights only influence ranking, never liveness or eligibility.
    inline std::vector<unsigned> register_weights(const Program &program, size_t first, size_t end) {
        std::vector<int> depth(end - first + 1);
        for (size_t pc = first; pc < end; ++pc) {
            const auto &ins = program.inc[pc];
            const auto op = ins.instruction;
            if (!((op >= JMP && op <= JB) || (op >= JAE && op <= JNS)))
                continue;
            const auto target = program.labels.find(ins.op1.op);
            if (target == program.labels.end() || target->second.second)
                continue;
            const auto start = target->second.first;
            if (start >= first && start < pc) {
                ++depth[start - first];
                --depth[pc + 1 - first];
            }
        }
        int active = 0;
        std::vector<unsigned> weights(end - first);
        for (size_t i = 0; i < weights.size(); ++i) {
            active += depth[i];
            // Cap the bonus since several branches may share one loop header.
            weights[i] = active == 0 ? 1 : active == 1 ? 8 : 32;
        }
        return weights;
    }

    // Separate units can share named slots. Only treat calls as isolated
    // when no linked unit refers back to the caller's storage.
    inline bool isolated_units(const Program &p, std::unordered_set<std::string> &foreign) {
        const auto qualified = p.name + ".";
        const auto prefix = p.name + "_";
        auto references = [&](const Operand &op) {
            return op.object == p.name || op.op.starts_with(qualified) || op.op.starts_with(prefix);
        };
        std::unordered_set<const Program *> visited;
        auto visit = [&](auto &self, const Program &unit) -> bool {
            if (!visited.insert(&unit).second) return false;
            foreign.insert(unit.name);
            return std::any_of(unit.inc.begin(), unit.inc.end(), [&](const Instruction &i) {
                return references(i.op1) || references(i.op2) || references(i.op3) ||
                       std::any_of(i.vop.begin(), i.vop.end(), references);
            }) || std::any_of(unit.objects.begin(), unit.objects.end(), [&](const auto &child) {
                return child && self(self, *child);
            });
        };
        return !p.object && std::none_of(p.objects.begin(), p.objects.end(), [&](const auto &unit) {
            return unit && visit(visit, *unit);
        });
    }

    // Track private integer slots in a closed main frame. Keep uncertain
    // aliases, externally visible slots and unsupported frames on the
    // existing lowering path. Each bit represents one slot, never a register.
    class IntegerFlow {
        using Mask = uint64_t;
        static constexpr Mask flags = Mask{1} << 63;
        std::unordered_map<std::string, Mask> bits;
        std::vector<Mask> live, after, defs;
        std::vector<bool> entry, pure_move;
        Mask preserved = 0;
        bool wide_call = false;

        Mask bit(const std::string &name) const {
            auto it = bits.find(name);
            return it == bits.end() ? 0 : it->second;
        }
        static bool branch(Inc op) {
            return (op >= JMP && op <= JB) || (op >= JAE && op <= JNS);
        }

    public:
        explicit IntegerFlow(Program &p, bool enabled = true) {
            if (!enabled || p.object || p.inc.empty()) return;
            std::unordered_set<std::string> foreign;
            if (!isolated_units(p, foreign)) return;
            auto external = [&](const Operand &arg) {
                const auto dot = arg.op.find('.');
                return dot != std::string::npos && foreign.contains(arg.op.substr(0, dot));
            };
            size_t end = p.inc.size();
            entry.resize(end + 1);
            for (const auto &[label, where] : p.labels) {
                if (where.first > p.inc.size()) return;
                if (where.second) end = std::min(end, size_t(where.first));
                entry[where.first] = true;
            }
            if (!end) return;
            // A local CALL can access any named slot in the callee. Exclude
            // every slot referenced outside main, even through nested calls.
            std::unordered_set<std::string> shared;
            if (end < p.inc.size()) {
                const auto last = p.inc[end - 1].instruction;
                if (last != DONE && last != EXIT && last != JMP) return;
                for (size_t pc = end; pc < p.inc.size(); ++pc) {
                    const auto &i = p.inc[pc];
                    if (branch(i.instruction) && (!p.labels.contains(i.op1.op) ||
                        p.labels.at(i.op1.op).first < end)) return;
                    auto record = [&](const Operand &arg) {
                        const auto dot = arg.op.rfind('.');
                        shared.insert(arg.op.substr(dot == std::string::npos ? 0 : dot + 1));
                    };
                    record(i.op1); record(i.op2); record(i.op3);
                    for (const auto &arg : i.vop) record(arg);
                }
            }
            // Validate the whole frame before allowing any transformation.
            for (size_t pc = 0; pc < end; ++pc) {
                const auto &i = p.inc[pc];
                const auto op = i.instruction;
                if (branch(op)) {
                    if (!p.labels.contains(i.op1.op) || p.labels.at(i.op1.op).first >= end) return;
                } else if (op == CALL) {
                    if (!external(i.op1) && (!p.labels.contains(i.op1.op) || !p.labels.at(i.op1.op).second)) return;
                } else if (!(op >= ADD && op <= CMP) && op != NEG && op != MOV &&
                           op != INVOKE && op != RETURN && op != PRINT && op != EXIT && op != DONE &&
                           op != PUSH && op != POP) {
                    return;
                }
                if ((op == INVOKE && i.vop.size() > 2) || (op == PRINT && i.vop.size() > 1))
                    wide_call = true;
                auto plain = [&](const Operand &arg) {
                    if ((op == CALL && &arg == &i.op1) || branch(op)) return true;
                    if ((!arg.object.empty() || arg.op.find('.') != std::string::npos) && !external(arg)) return false;
                    if (!p.isVariable(arg.op)) return true;
                    const auto &v = p.getVariable(arg.op);
                    return v.type == VarType::VAR_INTEGER || (op == PRINT && &arg == &i.op1);
                };
                if (!plain(i.op1) || !plain(i.op2) || !plain(i.op3) ||
                    !std::all_of(i.vop.begin(), i.vop.end(), plain)) return;
            }
            auto track = [&](const Operand &arg) {
                if (shared.contains(arg.op) || bits.size() >= 63 || arg.op.empty() || arg.op == "rax" ||
                    bits.contains(arg.op) || external(arg)) return;
                const auto var = p.vars.find(p.name + "." + arg.op);
                if (var != p.vars.end() && !var->second.is_global && var->second.type == VarType::VAR_INTEGER)
                    bits.emplace(arg.op, Mask{1} << bits.size());
            };
            for (size_t pc = 0; pc < end; ++pc) {
                const auto &i = p.inc[pc];
                track(i.op1); track(i.op2); track(i.op3);
                for (const auto &arg : i.vop) track(arg);
            }
            if (bits.empty()) return;

            live.resize(end + 1);
            after.resize(end);
            defs.resize(end);
            pure_move.resize(end);
            std::vector<Mask> uses(end);
            std::vector<size_t> targets(end, end);
            for (size_t pc = 0; pc < end; ++pc) {
                const auto &i = p.inc[pc];
                const auto op = i.instruction;
                if (branch(op)) {
                    targets[pc] = p.labels.at(i.op1.op).first;
                    if (op != JMP) uses[pc] = flags;
                    continue;
                }
                const auto dst = bit(i.op1.op);
                const bool arithmetic = (op >= ADD && op <= MOD) || op == NEG;
                if (op == MOV || op == RETURN || op == POP || arithmetic) defs[pc] = dst;
                if (op == CMP) defs[pc] = flags;
                pure_move[pc] = dst && op == MOV && (bit(i.op2.op) || integer_literal(i.op2));
                // POP may disappear when the backend removes balanced saves.
                // Conservatively retain the incoming value on that path.
                if (op == CMP || op == EXIT || op == PRINT || op == PUSH || op == POP ||
                    (arithmetic && i.op3.op.empty()))
                    uses[pc] = dst;
                uses[pc] |= bit(i.op2.op) | bit(i.op3.op);
                for (const auto &arg : i.vop) uses[pc] |= bit(arg.op);
            }
            // Iterate to a fixed point so back edges and either successor of
            // a conditional contribute to live-out, including loop-carried uses.
            bool changed;
            do {
                changed = false;
                for (size_t pc = end; pc-- > 0;) {
                    const auto op = p.inc[pc].instruction;
                    Mask out = live[targets[pc]];
                    if (op != JMP && op != EXIT && op != DONE) out |= live[pc + 1];
                    after[pc] = out;
                    // A dead, side-effect-free copy doesn't keep its source
                    // alive. This also removes chains of unused assignments.
                    const Mask in = pure_move[pc] && !(out & defs[pc]) ? out : uses[pc] | (out & ~defs[pc]);
                    changed |= in != live[pc];
                    live[pc] = in;
                }
            } while (changed);
            for (size_t pc = 0; pc < end; ++pc) {
                const auto op = p.inc[pc].instruction;
                if (op == INVOKE || op == PRINT || op == CALL) preserved |= after[pc];
                // Freeing program arguments can run before loading exit status.
                if (op == EXIT || (op == INVOKE && p.inc[pc].op1.op == "exit"))
                    preserved |= live[pc];
            }
        }

        bool tracked(const std::string &name) const { return bit(name) != 0; }
        bool available() const { return !bits.empty(); }
        bool live_on_entry(const std::string &name) const {
            const Mask slot = bit(name);
            return !slot || (live.front() & slot);
        }
        bool temporary(const std::string &name) const {
            return bit(name) && !(preserved & bit(name));
        }
        bool narrow_calls() const { return !wide_call; }

        // Reuse a dying source's register for its copy only when the two
        // slots never interfere, including on paths that bypass the copy.
        std::string copy_source(const Program &p, const std::string &dst) const {
            const auto d = bit(dst);
            if (!d || live_on_entry(dst)) return {};
            for (size_t pc = 0; pc < after.size(); ++pc) {
                const auto &i = p.inc[pc];
                if (i.instruction != MOV || i.op1.op != dst) continue;
                const auto s = bit(i.op2.op);
                if (!s || s == d || (after[pc] & s)) continue;
                for (size_t n = 0; n < after.size(); ++n) {
                    const Mask occupied = after[n] | defs[n];
                    if ((occupied & s) && (occupied & d)) return {};
                    if (p.inc[n].instruction != MOV && (defs[n] & (s | d)) &&
                        (live[n] & (s | d) & ~defs[n])) return {};
                }
                return i.op2.op;
            }
            return {};
        }
        // Assign only registers the backend leaves free during argument setup.
        // Keep one save/restore per distinct nonvolatile register.
        void allocate(const Program &p, const std::vector<std::pair<std::string, size_t>> &ranked,
                      const std::vector<std::string> &scratch, const std::vector<std::string> &saved,
                      size_t saved_threshold, std::unordered_map<std::string, std::string> &assigned,
                      std::vector<std::string> &saves, bool leaf) const {
            size_t next = 0;
            std::unordered_set<std::string> paired;
            for (const auto &[slot, score] : ranked) {
                if (score < 2) break;
                const auto source = copy_source(p, slot);
                if (assigned.contains(source) && !paired.contains(source) &&
                    (temporary(slot) || !temporary(source))) {
                    assigned[slot] = assigned.at(source);
                    paired.insert(source);
                    paired.insert(slot);
                } else if (next < scratch.size() && (leaf || temporary(slot))) {
                    assigned[slot] = scratch[next++];
                } else if (saves.size() < saved.size() && score >= saved_threshold) {
                    assigned[slot] = saved[saves.size()];
                    saves.push_back(assigned.at(slot));
                }
            }
        }

        // Emit a private copy only if a rewrite fires. The caller restores the
        // original VM instruction stream and label addresses after lowering.
        std::vector<Instruction> rewrite(const Program &p, std::vector<size_t> &offset) const {
            if (bits.empty()) return {};
            std::vector<Instruction> result;
            const auto &code = p.inc;
            auto begin = [&](size_t pc) {
                if (offset.empty()) {
                    offset.resize(code.size() + 1);
                    result.reserve(code.size());
                    for (size_t j = 0; j < pc; ++j) {
                        offset[j] = j;
                        result.push_back(code[j]);
                    }
                }
                offset[pc] = result.size();
            };
            for (size_t pc = 0; pc < code.size(); ++pc) {
                const auto &i = code[pc];
                const Mask dst = pc < after.size() ? bit(i.op1.op) : 0;
                if (dst && pure_move[pc] && !(after[pc] & dst)) {
                    begin(pc);
                    continue;
                }
                // Forward a copy through an optional logical NOT directly
                // into the comparison. Negating the branch changes the
                // flags, so they must be dead on both outgoing edges.
                const bool copy = i.instruction == MOV && bit(i.op2.op);
                size_t cmp_pc = pc + (copy ? 1 : 0);
                if (dst && cmp_pc < after.size() && (copy || i.instruction == NOT)) {
                    const bool negate = code[cmp_pc].instruction == NOT && code[cmp_pc].op1.op == i.op1.op;
                    if (negate) ++cmp_pc;
                    if (cmp_pc + 1 < after.size() && !entry[pc + 1] && !entry[cmp_pc] &&
                        !entry[cmp_pc + 1] && code[cmp_pc].instruction == CMP &&
                        code[cmp_pc].op1.op == i.op1.op && integer_literal(code[cmp_pc].op2) &&
                        !(after[cmp_pc + 1] & dst)) {
                        const auto jump = code[cmp_pc + 1].instruction;
                        const bool zero_test = jump == JE || jump == JZ || jump == JNE || jump == JNZ;
                        if ((!negate && branch(jump) && jump != JMP) ||
                            (negate && zero_test && code[cmp_pc].op2.op == "0" && !(after[cmp_pc + 1] & flags))) {
                            begin(pc);
                            result.push_back(code[cmp_pc]);
                            if (copy) result.back().op1 = i.op2;
                            result.push_back(code[cmp_pc + 1]);
                            if (negate) result.back().instruction = (jump == JE || jump == JZ) ? JNE : JE;
                            pc = cmp_pc + 1;
                            continue;
                        }
                    }
                }
                if (!offset.empty()) {
                    offset[pc] = result.size();
                    result.push_back(i);
                }
            }
            if (!offset.empty()) offset.back() = result.size();
            return result;
        }

    private:
        static bool integer_literal(const Operand &op) {
            if (op.type != OperandType::OP_CONSTANT || op.op.empty()) return false;
            int64_t value;
            auto end = op.op.data() + op.op.size();
            auto parsed = std::from_chars(op.op.data(), end, value);
            return parsed.ec == std::errc{} && parsed.ptr == end;
        }
    };

    class ScopedIntegerLowering {
        Program &program;
        std::vector<Instruction> original;
        decltype(Program::labels) labels;
    public:
        explicit ScopedIntegerLowering(Program &p) : program(p) {
            std::vector<size_t> offset;
            original = IntegerFlow(p).rewrite(p, offset);
            if (offset.empty()) return;
            labels = p.labels;
            for (auto &[name, location] : p.labels) location.first = offset[location.first];
            original.swap(p.inc);
        }
        ~ScopedIntegerLowering() {
            if (!original.empty()) {
                original.swap(program.inc);
                labels.swap(program.labels);
            }
        }
        ScopedIntegerLowering(const ScopedIntegerLowering &) = delete;
        ScopedIntegerLowering &operator=(const ScopedIntegerLowering &) = delete;
    };
}
