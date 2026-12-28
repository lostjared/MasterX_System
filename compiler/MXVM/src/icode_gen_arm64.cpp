/**
 * @file icode_gen_arm64.cpp
 * @brief Darwin AArch64 native code generator.
 *
 * This backend deliberately uses the Darwin AArch64 calling convention:
 * x0-x7 carry integer/pointer arguments, x29/x30 are the frame/link pair,
 * and symbols use the leading underscore required by the Mach-O assembler.
 */
#include "mxvm/icode.hpp"
#include "graphics_native_signature.hpp"
#include "native_registers.hpp"
#include "native_return_moves.hpp"
#include "../modules/sdl/mx_sdl.h"
#include "../modules/std/mx_std.h"

#include <bit>
#include <tuple>
#include <optional>

#include <cstdint>
#include <cctype>
#include <cstring>
#include <iomanip>
#include <limits>
#include <sstream>
#include <algorithm>
#include <unordered_set>
#include <unordered_map>
#include <utility>

namespace mxvm {
namespace {

using native::RealType;

/** @brief Describe native signatures that differ from the VM word ABI. */
const native::CallSignature *find_native_signature(std::string_view name) {
    if (const auto *signature = native::find_graphics_signature(name))
        return signature;
// Only the prototype is needed. Taking the address here would make
    // unoptimized compiler builds depend on the optional runtime symbols.
#define MXVM_SIGNATURE(function) {#function, native::call_signature(static_cast<decltype(&::function)>(nullptr))}
    static const std::unordered_map<std::string_view, native::CallSignature> signatures{
        MXVM_SIGNATURE(argc), MXVM_SIGNATURE(rand), MXVM_SIGNATURE(strcmp),
        MXVM_SIGNATURE(strncmp), MXVM_SIGNATURE(memcmp), MXVM_SIGNATURE(atoi),
        MXVM_SIGNATURE(fclose), MXVM_SIGNATURE(fflush), MXVM_SIGNATURE(fseek),
        MXVM_SIGNATURE(feof), MXVM_SIGNATURE(ferror), MXVM_SIGNATURE(fgetc),
        MXVM_SIGNATURE(fputc), MXVM_SIGNATURE(puts), MXVM_SIGNATURE(putchar),
        MXVM_SIGNATURE(fputs), MXVM_SIGNATURE(remove), MXVM_SIGNATURE(rename), MXVM_SIGNATURE(system),
        MXVM_SIGNATURE(getchar), MXVM_SIGNATURE(ungetc), MXVM_SIGNATURE(fgetpos),
        MXVM_SIGNATURE(fsetpos), MXVM_SIGNATURE(strcoll), MXVM_SIGNATURE(getc), MXVM_SIGNATURE(putc),
        MXVM_SIGNATURE(isalnum), MXVM_SIGNATURE(isblank), MXVM_SIGNATURE(iscntrl), MXVM_SIGNATURE(isgraph),
        MXVM_SIGNATURE(islower), MXVM_SIGNATURE(isprint), MXVM_SIGNATURE(ispunct), MXVM_SIGNATURE(isupper),
        MXVM_SIGNATURE(isxdigit), MXVM_SIGNATURE(isdigit), MXVM_SIGNATURE(isalpha), MXVM_SIGNATURE(isspace),
        MXVM_SIGNATURE(toupper), MXVM_SIGNATURE(tolower),
        MXVM_SIGNATURE(create_window), MXVM_SIGNATURE(create_renderer), MXVM_SIGNATURE(load_texture),
        MXVM_SIGNATURE(init_text), MXVM_SIGNATURE(load_font), MXVM_SIGNATURE(poll_event),
        MXVM_SIGNATURE(get_event_type), MXVM_SIGNATURE(get_key_code),
        MXVM_SIGNATURE(render_texture), MXVM_SIGNATURE(draw_text)
    };
#undef MXVM_SIGNATURE
    const auto found = signatures.find(name);
    return found == signatures.end() ? nullptr : &found->second;
}

/** @brief Number of named arguments before the Darwin variadic stack area. */
std::optional<size_t> variadic_prefix(std::string_view name) {
    if (name == "printf") return 1;
    if (name == "fprintf" || name == "sprintf") return 2;
    if (name == "snprintf") return 3;
    return std::nullopt;
}

bool is_stream(const Variable &var) {
    return var.type == VarType::VAR_EXTERN &&
        (var.var_name == "stdin" || var.var_name == "stdout" || var.var_name == "stderr");
}

void emit_call_result(std::ostream &out, const native::CallSignature *signature) {
    if (signature && signature->float_result)
        out << "\tfcvt d0, s0\n";
    else if (signature && signature->int_result)
        out << "\tsxtw x0, w0\n";
}

std::string arm_symbol(Program &program, const Operand &operand) {
    if ((operand.op == "stdin" || operand.op == "stdout" || operand.op == "stderr") &&
        program.isVariable(operand.op) && is_stream(program.getVariable(operand.op)))
        return program.getPlatformSymbolName(program.name + "_" + operand.op);
    return program.getPlatformSymbolName(program.getMangledName(operand));
}

void emit_imm(std::ostream &out, const std::string &reg, const std::string &text) {
    int64_t value = 0;
    try {
        value = std::stoll(text, nullptr, 0);
    } catch (...) {
        throw mx::Exception("ARM64: invalid integer constant: " + text);
    }
    const uint64_t bits = static_cast<uint64_t>(value);
    if (value >= -65536 && value <= 65535) {
        out << "\tmov " << reg << ", #" << value << "\n";
        return;
    }
    const bool invert = [&] {
        unsigned zero = 0, ones = 0;
        for (unsigned shift = 0; shift < 64; shift += 16) {
            const auto word = (bits >> shift) & 0xffffu;
            zero += word == 0;
            ones += word == 0xffffu;
        }
        return ones > zero;
    }();
    const uint64_t seed = invert ? ~bits : bits;
    const unsigned first = seed == 0 ? 0 : std::countr_zero(seed) / 16 * 16;
    out << (invert ? "\tmovn " : "\tmovz ") << reg << ", #" << ((seed >> first) & 0xffffu);
    if (first) out << ", lsl #" << first;
    out << "\n";
    for (unsigned shift = 0; shift < 64; shift += 16) {
        if (shift == first || ((seed >> shift) & 0xffffu) == 0) continue;
        out << "\tmovk " << reg << ", #" << ((bits >> shift) & 0xffffu);
        if (shift) out << ", lsl #" << shift;
        out << "\n";
    }
}

void emit_address(std::ostream &out, const std::string &reg, const std::string &symbol) {
    out << "\tadrp " << reg << ", " << symbol << "@PAGE\n";
    out << "\tadd " << reg << ", " << reg << ", " << symbol << "@PAGEOFF\n";
}

void emit_load(Program &program, std::ostream &out, const std::string &reg, const Operand &operand,
               bool address = false) {
    if (!program.isVariable(operand.op)) {
        if (operand.type != OperandType::OP_CONSTANT)
            throw mx::Exception("ARM64: expected a constant or variable operand");
        emit_imm(out, reg, operand.op);
        return;
    }
    const Variable &variable = program.getVariable(operand.op);
    const std::string symbol = arm_symbol(program, operand);
    if (address || variable.type == VarType::VAR_STRING) {
        emit_address(out, reg, symbol);
    } else {
        emit_address(out, "x16", symbol);
        if (variable.type == VarType::VAR_BYTE)
            out << "\tldrb w" << reg.substr(1) << ", [x16]\n";
        else
            out << "\tldr " << reg << ", [x16]\n";
    }
}

void emit_store(Program &program, std::ostream &out, const std::string &reg, const Operand &operand) {
    if (!program.isVariable(operand.op))
        throw mx::Exception("ARM64: store destination must be a variable: " + operand.op);
    emit_address(out, "x16", arm_symbol(program, operand));
    if (program.getVariable(operand.op).type == VarType::VAR_BYTE)
        out << "\tstrb w" << reg.substr(1) << ", [x16]\n";
    else
        out << "\tstr " << reg << ", [x16]\n";
}

void emit_float_load(Program &program, std::ostream &out, const std::string &reg, const Operand &operand) {
    if (!program.isVariable(operand.op)) {
        double value = 0.0;
        try {
            value = std::stod(operand.op);
        } catch (...) {
            throw mx::Exception("ARM64: invalid floating-point constant: " + operand.op);
        }
        uint64_t bits = 0;
        std::memcpy(&bits, &value, sizeof(bits));
        emit_imm(out, "x16", std::to_string(static_cast<int64_t>(bits)));
        out << "\tfmov " << reg << ", x16\n";
        return;
    }
    const auto type = program.getVariable(operand.op).type;
    if (type == VarType::VAR_INTEGER || type == VarType::VAR_BYTE) {
        /** @brief Mixed arithmetic and comparisons require a numeric conversion.
         * Loading the integer bits into a floating-point register changes
         * values such as the screen width into tiny subnormal numbers. */
        emit_load(program, out, "x17", operand);
        out << "\tscvtf " << reg << ", x17\n";
    } else {
        emit_address(out, "x16", arm_symbol(program, operand));
        out << "\tldr " << reg << ", [x16]\n";
    }
}

void emit_float_store(Program &program, std::ostream &out, const std::string &reg, const Operand &operand) {
    if (!program.isVariable(operand.op))
        throw mx::Exception("ARM64: floating-point destination must be a variable");
    emit_address(out, "x16", arm_symbol(program, operand));
    out << "\tstr " << reg << ", [x16]\n";
}

void emit_float_argument(Program &program, std::ostream &out, size_t reg,
                         const Operand &operand, RealType real) {
    const std::string n = std::to_string(reg);
    if (!program.isVariable(operand.op) || program.getVariable(operand.op).type == VarType::VAR_FLOAT) {
        emit_float_load(program, out, "d" + n, operand);
    } else {
        emit_load(program, out, "x17", operand);
        out << "\tscvtf d" << n << ", x17\n";
    }
    if (real == RealType::single)
        out << "\tfcvt s" << n << ", d" << n << "\n";
}

void emit_integer_argument(Program &program, std::ostream &out,
                           const std::string &reg, const Operand &operand) {
    if (program.isVariable(operand.op) && program.getVariable(operand.op).type == VarType::VAR_FLOAT) {
        emit_float_load(program, out, "d16", operand);
        out << "\tfcvtzs " << reg << ", d16\n";
    } else {
        emit_load(program, out, reg, operand);
    }
}

unsigned stride_shift(const Operand &operand) {
    const auto stride = std::stoll(operand.op, nullptr, 0);
    if (stride == 1) return 0;
    if (stride == 2) return 1;
    if (stride == 4) return 2;
    if (stride == 8) return 3;
    return 99;
}

void adjust_stack(std::ostream &out, const char *op, size_t bytes) {
    if (bytes <= 4095)
        out << "\t" << op << " sp, sp, #" << bytes << "\n";
    else {
        emit_imm(out, "x16", std::to_string(bytes));
        out << "\t" << op << " sp, sp, x16\n";
    }
}

struct ArmFrame {
    size_t outgoing = 0;
    size_t saves = 0;
    bool fixed = true;
    bool uses_x19 = false;
    std::unordered_map<std::string, unsigned> registers;

    size_t size() const { return (outgoing + saves + 15) & ~size_t(15); }
    size_t header() const { return (16 + 8 * (uses_x19 + registers.size()) + 15) & ~size_t(15); }
};

void emit_prologue(std::ostream &out, const ArmFrame &frame) {
    out << "\tstp x29, x30, [sp, #-" << frame.header() << "]!\n\tmov x29, sp\n";
    if (frame.uses_x19) out << "\tstr x19, [sp, #16]\n";
    const size_t first = frame.uses_x19 ? 24 : 16;
    for (size_t i = 0; i < frame.registers.size(); i += 2) {
        if (i + 1 < frame.registers.size())
            out << "\tstp x" << 20 + i << ", x" << 21 + i
                << ", [sp, #" << first + 8 * i << "]\n";
        else
            out << "\tstr x" << 20 + i << ", [sp, #" << first + 8 * i << "]\n";
    }
    if (frame.size()) adjust_stack(out, "sub", frame.size());
}

void emit_epilogue(std::ostream &out, const ArmFrame &frame) {
    if (frame.size()) out << "\tmov sp, x29\n";
    if (frame.uses_x19) out << "\tldr x19, [sp, #16]\n";
    const size_t first = frame.uses_x19 ? 24 : 16;
    for (size_t i = 0; i < frame.registers.size(); i += 2) {
        if (i + 1 < frame.registers.size())
            out << "\tldp x" << 20 + i << ", x" << 21 + i
                << ", [sp, #" << first + 8 * i << "]\n";
        else
            out << "\tldr x" << 20 + i << ", [sp, #" << first + 8 * i << "]\n";
    }
    out << "\tldp x29, x30, [sp], #" << frame.header() << "\n\tret\n";
}

/** @brief Replace canonical scalar accesses to private, initialized locals
 * with their assigned frame registers. These symbols have no aliases.
 */
std::string lower_frame_registers(const std::string &body,
                                  const std::unordered_map<std::string, unsigned> &registers) {
    if (registers.empty()) return body;
    std::istringstream input(body);
    std::vector<std::string> code;
    for (std::string line; std::getline(input, line);) code.push_back(std::move(line));
    std::ostringstream out;
    for (size_t i = 0; i < code.size(); ++i) {
        const auto &line = code[i];
        if (i + 2 < code.size() && line.starts_with("\tadrp x16, ") && line.ends_with("@PAGE")) {
            const auto symbol = line.substr(11, line.size() - 16);
            const auto found = registers.find(symbol);
            const auto &mem = code[i + 2];
            if (found != registers.end() && code[i + 1] == "\tadd x16, x16, " + symbol + "@PAGEOFF" &&
                (mem.starts_with("\tldr x") || mem.starts_with("\tstr x")) &&
                mem.ends_with(", [x16]")) {
                const auto reg = mem.substr(5, mem.find(',') - 5);
                const auto local = "x" + std::to_string(found->second);
                if (mem.starts_with("\tldr ")) out << "\tmov " << reg << ", " << local << "\n";
                else out << "\tmov " << local << ", " << reg << "\n";
                i += 2;
                continue;
            }
        }
        out << line << '\n';
    }
    return out.str();
}

/** @brief Reserve x9-x15 and d17-d23 for repeated scalar accesses. The instruction
 * emitter uses x0-x7/d0-d7 for arguments and x16/x17/d16 for scratch.
 * Only fold the exact address/load and address/store sequences emitted above. */
void allocate_local_registers(std::ostream &out, const std::string &body,
                              const std::unordered_set<std::string> &aligned, size_t reserved) {
    struct Access {
        size_t line;
        std::string reg;
        bool store;
    };
    std::vector<std::string> lines;
    std::unordered_map<std::string, std::vector<Access>> uses;
    auto finish_block = [&] {
        // A cached value is dead after its last access in this block.
        // Reuse the slot for a later, disjoint lifetime of the same class.
        size_t integer[7]{}, floating[7]{};
        /** @brief Visit in source order so allocation is deterministic. */
        for (size_t i = 0; i < lines.size(); ++i) {
            if (!lines[i].starts_with("\tadrp x16, "))
                continue;
            auto it = uses.find(lines[i]);
            if (it == uses.end() || it->second.front().line != i)
                continue;
            const auto &accesses = it->second;
            if (accesses.size() < 2 || (accesses.size() == 2 &&
                !accesses.front().store && accesses.back().store))
                continue;
            const bool real = accesses.front().reg.front() == 'd';
            auto &busy_until = real ? floating : integer;
            size_t slot_index = 0;
            const size_t limit = std::size(busy_until) - (real ? 0 : reserved);
            while (slot_index < limit && busy_until[slot_index] > i)
                ++slot_index;
            if (slot_index == limit)
                continue;
            busy_until[slot_index] = accesses.back().line + 1;
            const std::string slot = (real ? "d" : "x") + std::to_string((real ? 17 : 9) + slot_index);
            const std::string move = real ? "\tfmov " : "\tmov ";
            const Access *last_store = nullptr;
            for (const auto &a : accesses)
                if (a.store) last_store = &a;
            for (const auto &a : accesses) {
                /** @brief Keep the first read and final write in memory. Intermediate
                 * writes stay in the register until overwritten. */
                if (&a == &accesses.front() && !a.store) {
                    lines[a.line + 2] += "\n" + move + slot + ", " + a.reg;
                } else if (&a == last_store) {
                    if (&a != &accesses.back())
                        lines[a.line + 2] += "\n" + move + slot + ", " + a.reg;
                } else {
                    lines[a.line].clear();
                    lines[a.line + 1].clear();
                    lines[a.line + 2] = move + (a.store ? slot + ", " + a.reg : a.reg + ", " + slot);
                }
            }
        }
        /** @brief Darwin's scaled 64-bit PAGEOFF relocation requires 8-byte
         * alignment. Only fold definitions whose layout we control here. */
        for (const auto &[address, accesses] : uses) {
            const auto symbol = address.substr(11, address.size() - 16);
            if (!aligned.contains(symbol))
                continue;
            for (const auto &access : accesses) {
                const size_t i = access.line;
                if (lines[i].empty())
                    continue;
                lines[i + 1].clear();
                auto &memory = lines[i + 2];
                memory.insert(memory.find(']'), ", " + symbol + "@PAGEOFF");
            }
        }
        for (const auto &line : lines)
            if (!line.empty()) out << line << '\n';
        lines.clear();
        uses.clear();
    };

    std::istringstream input(body);
    for (std::string line; std::getline(input, line);) {
        const size_t n = lines.size();
        if (n >= 2 && lines[n - 2].starts_with("\tadrp x16, ") &&
            lines[n - 2].ends_with("@PAGE") &&
            lines[n - 1] == "\tadd x16, x16, " + lines[n - 2].substr(11) + "OFF" &&
            (line.starts_with("\tldr ") || line.starts_with("\tstr ")) &&
            line.ends_with(", [x16]")) {
            const auto reg = line.substr(5, line.find(',') - 5);
            if (reg == "xzr" || reg == "x17" || (reg.size() == 2 &&
                (reg[0] == 'x' || reg[0] == 'd') && reg[1] >= '0' && reg[1] <= '7')) {
                auto &list = uses[lines[n - 2]];
                if (list.empty() || list.front().reg.front() == reg.front()) {
                    list.push_back({n - 2, reg, line.starts_with("\tstr ")});
                    lines.push_back(line);
                    continue;
                }
            }
        }
        /** @brief Calls clobber volatile registers. Indirect memory operations can
         * alias any variable. Never carry assignments across control flow. */
        if (!line.starts_with('\t') || line.starts_with("\tb") ||
            line.starts_with("\tcb") || line.starts_with("\ttb") ||
            line.starts_with("\tret") || line.find('[') != std::string::npos) {
            finish_block();
            out << line << '\n';
        } else {
            lines.push_back(line);
        }
    }
    finish_block();
}

/** @brief Extract the symbol from a canonical branch or Mach-O relocation. */
std::string_view arm64_reference(std::string_view line) {
    if (line.empty() || line.front() != '\t' || line.starts_with("\t.")) return {};
    if (const auto at = line.find('@'); at != std::string_view::npos) {
        const auto begin = line.find_last_of(" ,\t", at);
        if (begin != std::string_view::npos) return line.substr(begin + 1, at - begin - 1);
    }
    if (line.starts_with("\tb ") || line.starts_with("\tbl ") || line.starts_with("\tb.") ||
        line.starts_with("\tcbz ") || line.starts_with("\tcbnz ") ||
        line.starts_with("\ttbz ") || line.starts_with("\ttbnz "))
        return line.substr(line.rfind(' ') + 1);
    return {};
}

/** @brief Operate on the backend's own canonical assembly, before assembly by clang.
 * Local register-cache moves have no users beyond their basic block. */
void finish_arm64(std::ostream &out, const std::string &body, bool private_slots,
                  const std::string &unit, std::unordered_set<std::string> scratch,
                  const std::unordered_set<std::string> &procedures, size_t reserved) {
    std::vector<std::string> code;
    std::unordered_map<std::string, unsigned> refs;
    std::istringstream input(body);
    for (std::string line; std::getline(input, line);) {
        if (const auto symbol = arm64_reference(line); !symbol.empty())
            ++refs[std::string(symbol)];
        code.push_back(line);
    }
    auto compact = [&] { std::erase(code, std::string{}); };
    /** @brief A branch diamond with two tests and a shared true/false arm.
     * The second operand is an ordinary private integer, so loading it
     * unconditionally is safe. CCMP supplies the skipped test's Z flag. */
    for (size_t i = 0; private_slots && i+13 < code.size(); ++i) {
        auto *a = code.data()+i;
        if (!a[0].starts_with("\tb.") || !a[1].starts_with("\tadrp x16, _" + unit + "_") ||
            !a[2].starts_with("\tldr x0, [x16, ") || a[3] != "\tcmp x0, #0" ||
            !(a[4].starts_with("\tb.eq ") || a[4].starts_with("\tb.ne ")) ||
            !a[6].starts_with("\tadrp x16, _" + unit + "_") || !a[7].starts_with("\tstr x0, [x16, ") ||
            !a[8].starts_with("\tb .") || a[6] != a[11] || a[7] != a[12]) continue;
        const auto arm = a[4].substr(6);
        if (a[0].substr(6) != arm || refs[arm] != 2 || a[9] != arm + ":" ||
            a[13] != a[8].substr(3) + ":") continue;
        if (!arm.starts_with(".AND_ZERO_") && !arm.starts_with(".OR_ONE_")) continue;
        bool replaces_flags = false;
        for (size_t j = i+14; j < code.size(); ++j) {
            const auto &line = code[j];
            if (line.starts_with("\tcmp ") || line.starts_with("\tfcmp ") ||
                line.starts_with("\tbl ") || line == "\tret") {
                replaces_flags = true;
                break;
            }
            if (line.starts_with("\tb") || line.starts_with("\tc") || line.starts_with("\ttb")) break;
        }
        if (!replaces_flags) continue;
        const bool is_or = a[4].starts_with("\tb.ne ");
        if (a[5] != (is_or ? "\tmov x0, #0" : "\tmov x0, #1") ||
            a[10] != (is_or ? "\tmov x0, #1" : "\tmov x0, #0")) continue;
        const std::string cond = a[0].substr(3,2);
        const char *inverse = cond == "eq" ? "ne" : cond == "ne" ? "eq" :
                              cond == "lt" ? "ge" : cond == "gt" ? "le" : nullptr;
        if (!inverse) continue;
        --refs[a[8].substr(3)];
        a[0].clear();
        a[3] = std::string("\tccmp x0, #0, #") + (is_or ? "0, " : "4, ") + inverse;
        a[4] = "\tcset x0, ne";
        a[5].clear();
        for (int j = 8; j <= 12; ++j) a[j].clear();
    }
    for (auto &line : code)
        if (line.starts_with(".") && line.ends_with(':') && !refs.contains(line.substr(0,line.size()-1)))
            line.clear();
    compact();
    /** @brief Forward an immediately stored value to the following load. */
    for (size_t i = 0; i+3 < code.size(); ++i) {
        auto *a = code.data()+i;
        if (a[0].starts_with("\tadrp x16, _" + unit + "_") && a[0] == a[2] &&
            a[1].starts_with("\tstr x0, [x16, ") && a[3] == "\tldr" + a[1].substr(4)) {
            a[2].clear();
            a[3].clear();
        }
    }
    compact();
    /** @brief Only non-escaping scalar slots are candidates for dead stores. */
    std::unordered_map<std::string, size_t> targets;
    for (size_t i = 0; i < code.size(); ++i)
        if (code[i].ends_with(':')) targets[code[i].substr(0, code[i].size()-1)] = i;
    /** @brief Follow local calls and conservatively join all possible
     * return continuations. Native entry labels bypass the public slot shim. */
    std::vector<size_t> continuations;
    for (size_t j = 0; j < code.size(); ++j)
        if (code[j].starts_with("\tbl ") && targets.contains(code[j].substr(4)))
            continuations.push_back(j+1);
    auto dead_after = [&](size_t first, const std::string &symbol) {
        bool joined_returns = false;
        std::vector<size_t> todo{first};
        std::unordered_set<size_t> seen;
        while (!todo.empty()) {
            const size_t j = todo.back();
            todo.pop_back();
            if (j >= code.size()) return false;
            if (!seen.insert(j).second) continue;
            const auto &line = code[j];
            if (line == "\tbl _exit") continue;
            if (line == "\tret") {
                if (!joined_returns) todo.insert(todo.end(), continuations.begin(), continuations.end());
                joined_returns = true;
                continue;
            }
            if (line.starts_with("\tbl ") && targets.contains(line.substr(4))) {
                todo.push_back(targets.at(line.substr(4)));
                continue;
            }
            if (line.find(symbol + "@") != std::string::npos && !line.starts_with("\tadrp ")) {
                if (line.starts_with("\tstr ") && line.ends_with(", " + symbol + "@PAGEOFF]"))
                    continue;
                return false;
            }
            if (line.starts_with("\tb ") || line.starts_with("\tb.") ||
                line.starts_with("\tcb") || line.starts_with("\ttb")) {
                const auto target = targets.find(line.substr(line.rfind(' ')+1));
                if (target == targets.end()) return false;
                todo.push_back(target->second);
                if (line.starts_with("\tb ")) continue;
            }
            todo.push_back(j+1);
        }
        return true;
    };
    if (private_slots) {
        for (const auto *reg : {"rax","rbx","rcx","rdx","rsi","rdi","r8","r9","r10","r11"})
            scratch.insert("_" + unit + "_" + reg);
        std::unordered_set<std::string> read;
        for (const auto &line : code) {
            /** @brief A load into an argument register can use ADD @PAGEOFF followed
             * by LDR [x16]. Treat address materialization as a potential read,
             * just as dead_after does for the individual control-flow paths. */
            for (const auto &symbol : scratch) {
                if (line.find(symbol + "@PAGEOFF") != std::string::npos &&
                    !(line.starts_with("\tstr ") && line.ends_with(", " + symbol + "@PAGEOFF]")))
                    read.insert(symbol);
            }
        }
        for (size_t i = 0; i+1 < code.size(); ++i) {
            auto &a = code[i];
            if (!a.starts_with("\tadrp x16, ") || !a.ends_with("@PAGE")) continue;
            const auto symbol = a.substr(11,a.size()-16);
            if (scratch.contains(symbol) && code[i+1].starts_with("\tstr x") &&
                code[i+1].ends_with(", [x16, " + symbol + "@PAGEOFF]") &&
                (!read.contains(symbol) || dead_after(i+2, symbol))) {
                a.clear();
                code[i+1].clear();
            }
        }
    }
    compact();
    /** @brief Iterate backwards so dropping one copy can expose an earlier pair. */
    for (size_t i = code.size(); i-- > 0;) {
        auto &a = code[i];
        if (!a.starts_with("\tmov x") || !a.ends_with(", x0")) continue;
        const auto reg = a.substr(5, a.find(',')-5);
        // Frame values may still be live beyond the end of this block.
        if (reg != "x9" && !(reg.size() == 3 && reg[1] == '1' && reg[2] <= '5' - static_cast<int>(reserved))) continue;
        for (size_t j = i+1; j < code.size(); ++j) {
            auto &line = code[j];
            if (line.empty() || line.starts_with("\tadrp x16, ") ||
                line.starts_with("\tstr x0, [x16, ")) continue;
            if (line != "\tmov x0, " + reg) break;
            line.clear();
        }
        bool needed = false;
        for (size_t j = i+1; j < code.size(); ++j) {
            const auto &line = code[j];
            if (line.empty()) continue;
            if (line.ends_with(':') || line.starts_with("\tb") || line.starts_with("\tcb") ||
                line.starts_with("\ttb") || line == "\tret" || line.starts_with("\tmov " + reg + ", ")) break;
            if (line.find(reg) != std::string::npos) { needed = true; break; }
        }
        if (!needed) a.clear();
    }
    compact();
    for (size_t i = 0; i+1 < code.size(); ++i) {
        auto &a = code[i], &b = code[i+1];
        if (a == "\tcmp x0, #0" && (b.starts_with("\tb.eq ") || b.starts_with("\tb.ne "))) {
            /** @brief Only replace CMP when both successors overwrite flags first. */
            auto flags_dead = [&](size_t j) {
                std::unordered_set<size_t> visited;
                for (; j < code.size(); ++j) {
                    const auto &line = code[j];
                    if (line.starts_with("\tb ")) {
                        if (!visited.insert(j).second) return false;
                        const auto label = std::find(code.begin(), code.end(), line.substr(3)+":");
                        if (label == code.end()) return false;
                        j = label-code.begin();
                        continue;
                    }
                    if (line.starts_with("\tcmp ") || line.starts_with("\tfcmp ") ||
                        line == "\tret" || line.starts_with("\tbl ")) return true;
                    if (line.starts_with("\tb") || line.starts_with("\tcb") ||
                        line.starts_with("\tc") || line.starts_with("\ttb")) return false;
                }
                return false;
            };
            const auto target = std::find(code.begin(), code.end(), b.substr(6)+":");
            if (flags_dead(i+2) && flags_dead(target-code.begin())) {
                const bool negate = i >= 2 && code[i-1] == "\tcset x0, eq" && code[i-2] == "\tcmp x0, #0";
                const bool zero = b.starts_with("\tb.eq ") != negate;
                b = std::string(zero ? "\tcbz x0, " : "\tcbnz x0, ") + b.substr(6);
                a.clear();
                if (negate) { code[i-1].clear(); code[i-2].clear(); }
            }
        }
    }
    compact();
    /** @brief x8 is unused by this scalar backend (no indirect structure returns).
     * Cache one proven page per straight-line region, without assuming that
     * different symbols share a page at link time. */
    std::unordered_map<std::string, size_t> pages;
    for (size_t i = 0; i+1 < code.size(); ++i) {
        auto &line = code[i];
        if (line.ends_with(':') || line.starts_with("\tb") || line.starts_with("\tcb") ||
            line.starts_with("\ttb") || line == "\tret" || line.find("x8") != std::string::npos ||
            line.find("w8") != std::string::npos) {
            pages.clear();
            continue;
        }
        if (!line.starts_with("\tadrp x16, _" + unit + "_") || !line.ends_with("@PAGE") ||
            !(code[i+1].starts_with("\tldr ") || code[i+1].starts_with("\tstr ")) ||
            !code[i+1].ends_with("[x16, " + line.substr(11) + "OFF]")) continue;
        const auto [it, inserted] = pages.emplace(line, i);
        if (!inserted) {
            const auto first = it->second;
            code[first].replace(6, 3, "x8");
            for (size_t access : {first+1, i+1}) {
                auto &memory = code[access];
                memory.replace(memory.find("[x16")+1, 3, "x8");
            }
            line.clear();
            pages.clear();
        }
    }
    /** @brief A scaled access leaves the page base in x16 intact. */
    for (size_t i = 2; i < code.size(); ++i)
        if (code[i].starts_with("\tadrp x16, ") && code[i] == code[i-2] &&
            (code[i-1].starts_with("\tldr x0, [x16, ") || code[i-1].starts_with("\tstr x0, [x16, ")))
            code[i].clear();
    /** @brief Track scratch uses on both branch successors. Calls consume
     * argument registers and clobber the volatile register cache. */
    compact();
    std::unordered_set<size_t> void_returns;
    const auto scratch_dead = [&](size_t first, std::string_view reg) {
        std::vector<size_t> todo{first};
        std::unordered_set<size_t> seen;
        const std::string word = "w" + std::string(reg.substr(1));
        const auto mentions = [&](std::string_view line) {
            const auto token = [&](std::string_view target) {
                for (size_t pos = line.find(target); pos != std::string_view::npos; pos = line.find(target, pos + 1)) {
                    const auto ident = [](char ch) { return std::isalnum(static_cast<unsigned char>(ch)) || ch == '_'; };
                    const auto after = pos + target.size();
                    if ((!pos || !ident(line[pos - 1])) && (after == line.size() || !ident(line[after])))
                        return true;
                }
                return false;
            };
            return token(reg) || token(word);
        };
        while (!todo.empty()) {
            const auto j = todo.back();
            todo.pop_back();
            if (j >= code.size()) return false;
            if (!seen.insert(j).second) continue;
            const std::string_view line(code[j]);
            if (void_returns.contains(j) || line == "\tbl _free_program_args" ||
                (line == "\tbl _exit" && reg != "x0")) continue;
            if (line.starts_with("\tbl ") || line == "\tret" || line.starts_with("\tbr")) {
                if (reg == "x0" || (reg == "x1" && line.starts_with("\tbl "))) return false;
                continue;
            }
            if (line.starts_with("\tb ") || line.starts_with("\tb.") || line.starts_with("\tcb") ||
                line.starts_with("\ttb")) {
                if (mentions(line)) return false;
                const auto dest = targets.find(std::string(line.substr(line.rfind(' ') + 1)));
                if (dest == targets.end()) return false;
                todo.push_back(dest->second);
                if (line.starts_with("\tb ")) continue;
            } else if (mentions(line)) {
                const auto comma = line.find(',');
                const auto space = line.find(' ');
                if (comma == std::string_view::npos || space == std::string_view::npos ||
                    (line.substr(space+1, comma-space-1) != reg && line.substr(space+1, comma-space-1) != word) ||
                    mentions(line.substr(comma+1)) ||
                    !(line.starts_with("\tldr ") || line.starts_with("\tmov ") ||
                      line.starts_with("\tmovz ") || line.starts_with("\tmovn ") ||
                      line.starts_with("\tadrp ") || line.starts_with("\tadd ") ||
                      line.starts_with("\tsub ") || line.starts_with("\tmul ") ||
                      line.starts_with("\tsdiv ") || line.starts_with("\tmsub ") ||
                      line.starts_with("\tmadd ")))
                    return false;
                continue;
            }
            todo.push_back(j+1);
        }
        return true;
    };
    const auto callee_reg = [](std::string_view reg) {
        return reg.size() == 3 && reg.starts_with("x2") && reg[2] >= '0' && reg[2] <= '8';
    };
    const auto fold_copies = [&] {
        targets.clear();
        void_returns.clear();
        bool procedure = false;
        for (size_t j = 0; j < code.size(); ++j) {
            if (code[j].starts_with("\t.globl ")) procedure = procedures.contains(code[j].substr(8));
            if (procedure && code[j] == "\tret") void_returns.insert(j);
            if (code[j].ends_with(':')) targets.emplace(code[j].substr(0, code[j].size()-1), j);
        }
        for (size_t i = 0; i + 1 < code.size(); ++i) {
            auto &a = code[i], &b = code[i+1];
            if ((a.starts_with("\tb ") || a == "\tret") && b.starts_with("\tb ")) {
                b.clear();
                continue;
            }
            if (reserved && (a == "\tmov x15, x0" || (reserved == 2 && a == "\tmov x14, x0")) &&
                scratch_dead(i+1, a.substr(5, 3))) {
                a.clear();
                continue;
            }
            if (a.starts_with("\tmov x0, ") && scratch_dead(i+1, "x0")) {
                a.clear();
                continue;
            }
            if (a.starts_with("\tmov x") && a.find(", x") != std::string::npos &&
                (b.starts_with("\tadd x") || b.starts_with("\tsub x") || b.starts_with("\tmul x"))) {
                const auto dst = a.substr(5, a.find(',')-5);
                const auto src = a.substr(a.rfind(' ')+1);
                const auto prefix = b.substr(0, 5) + dst + ", " + dst + ", ";
                if (callee_reg(dst) && b.starts_with(prefix) && !b.ends_with(" " + dst) && src != "xzr") {
                    b.replace(7 + dst.size(), dst.size(), src);
                    a.clear();
                    continue;
                }
            }
            if (a.starts_with("\tmov x") && b.starts_with("\tmov x")) {
                const auto dst = a.substr(5, a.find(',')-5);
                const auto src = a.substr(a.find(',')+2);
                if (b == "\tmov " + src + ", " + dst) {
                    b.clear();
                    continue;
                }
                if ((dst == "x0" || dst == "x9" || (dst.size() == 3 && dst.starts_with("x1") &&
                    dst[2] <= '5')) && b.ends_with(", " + dst) && scratch_dead(i+2, dst)) {
                    b.replace(b.rfind(' ')+1, dst.size(), src);
                    a.clear();
                    continue;
                }
            }
            if (i+2 < code.size() && code[i+2] == "\tcmp x0, x1" &&
                a.starts_with("\tmov x0, ") && b.starts_with("\tmov x1, ") &&
                callee_reg(a.substr(9)) && callee_reg(b.substr(9)) &&
                scratch_dead(i+3, "x0") && scratch_dead(i+3, "x1")) {
                code[i+2] = "\tcmp " + a.substr(9) + ", " + b.substr(9);
                a.clear();
                b.clear();
                continue;
            }
            /** Fold an ALU operation into its final destination only when
             * the intervening copies and both scratch results are dead. */
            if (i+3 < code.size() && a.starts_with("\tmov x0, x") && b.starts_with("\tmov x1, x") &&
                b != "\tmov x1, x0" && (code[i+2] == "\tadd x0, x0, x1" ||
                code[i+2] == "\tsub x0, x0, x1" || code[i+2] == "\tmul x0, x0, x1") &&
                code[i+3].starts_with("\tmov x") && code[i+3].ends_with(", x0") &&
                callee_reg(code[i+3].substr(5, 3)) && scratch_dead(i+4, "x0") && scratch_dead(i+4, "x1")) {
                const auto dst = code[i+3].substr(5, 3);
                const auto src = a.substr(9);
                code[i+2] = code[i+2].substr(0, 5) + dst + ", " + src + ", " + b.substr(9);
                a.clear();
                b.clear();
                code[i+3].clear();
                continue;
            }
            if (a.starts_with("\tmov x0, x") && !a.ends_with("xzr")) {
                const auto src = a.substr(9);
                if ((b.starts_with("\tcbz x0, ") || b.starts_with("\tcbnz x0, ")) &&
                    targets.contains(std::string(arm64_reference(b))) && scratch_dead(i+2, "x0") &&
                    scratch_dead(targets.at(std::string(arm64_reference(b))), "x0")) {
                    b.replace(b.find("x0"), 2, src);
                    a.clear();
                } else if ((b.starts_with("\tcmp x0, #") || b.starts_with("\tcmn x0, #")) && scratch_dead(i+2, "x0")) {
                    b.replace(5, 2, src);
                    a.clear();
                } else if (i+2 < code.size() && callee_reg(src) &&
                    (b.starts_with("\tadd x0, x0, #") || b.starts_with("\tsub x0, x0, #")) &&
                    code[i+2] == "\tmov " + src + ", x0" && scratch_dead(i+3, "x0")) {
                    b.replace(9, 2, src);
                    b.replace(5, 2, src);
                    a.clear();
                    code[i+2].clear();
                } else if (i+5 < code.size() && callee_reg(src) && b.starts_with("\tmov ") &&
                    callee_reg(b.substr(5, 3)) && b.ends_with(", x0") &&
                    code[i+2] == "\tmov x0, " + b.substr(5, 3) &&
                    code[i+3].starts_with("\tmov x1, #") &&
                    code[i+4] == "\tmul x0, x0, x1" &&
                    code[i+5] == b && scratch_dead(i+6, "x0")) {
                    code[i+4] = "\tmul " + b.substr(5, 3) + ", " + src + ", x1";
                    a.clear();
                    b.clear();
                    code[i+2].clear();
                    code[i+5].clear();
                }
            } else if (a.starts_with("\tmov x1, ") && callee_reg(a.substr(9)) &&
                (b.starts_with("\tldr x") || (b.starts_with("\tstr x") && !b.starts_with("\tstr x1, "))) &&
                b.ends_with("[x0, x1, lsl #3]") && scratch_dead(i+2, "x1")) {
                b.replace(b.find(", x1,") + 2, 2, a.substr(9));
                a.clear();
            }
        }
    };
    for (size_t previous = code.size() + 1; previous != code.size();) {
        previous = code.size();
        fold_copies();
        compact();
    }

    /** @brief Collect surviving references before removing declarations.
     * A .globl is part of the unit ABI even when no instruction uses it. */
    std::unordered_set<std::string> referenced, exported;
    for (const auto &line : code) {
        if (line.starts_with("\t.globl ")) exported.insert(line.substr(8));
        if (const auto symbol = arm64_reference(line); !symbol.empty())
            referenced.emplace(symbol);
    }
    const auto prefix = "_" + unit + "_";
    for (size_t i = 0; i < code.size(); ++i) {
        auto &line = code[i];
        if (line.starts_with("\t.extern ")) {
            if (!referenced.contains(line.substr(9))) line.clear();
            continue;
        }
        std::string symbol;
        if (line.starts_with('.') && line.ends_with(':')) {
            symbol = line.substr(0, line.size() - 1);
        } else if (line.starts_with(prefix) && line.find(": .") != std::string::npos) {
            symbol = line.substr(0, line.find(':'));
        } else if (line.starts_with("\t.comm " + prefix)) {
            symbol = line.substr(7, line.find(',') - 7);
        } else if (line.starts_with("\t.zerofill __DATA,__bss," + prefix)) {
            const auto start = line.find(prefix);
            symbol = line.substr(start, line.find(',', start) - start);
        }
        if (symbol.empty() || referenced.contains(symbol) || exported.contains(symbol)) continue;
        if (i && code[i - 1] == "\t.p2align 3" && line.starts_with(prefix))
            code[i - 1].clear();
        line.clear();
    }
    for (const auto &line : code)
        if (!line.empty()) out << line << '\n';
}

}

void Program::arm64_generateCode(const Platform &, bool, std::ostream &output) {
    std::ostringstream out;
    add_standard();
    /** @brief Promote only startup allocations with a private pointer and
     * no use beyond indexed loads, stores, and the terminal release. */
    std::unordered_map<std::string, size_t> static_arrays;
    std::unordered_set<size_t> entry_points;
    for (const auto &[label, location] : labels)
        entry_points.insert(location.first);
    if (!object) {
        for (size_t pc = 0; pc < inc.size(); ++pc) {
            const auto &ins = inc[pc];
            if (pc && entry_points.contains(pc)) break;
            if (ins.instruction != ALLOC) break;
            if (ins.op2.op != "8" || ins.op3.type != OperandType::OP_CONSTANT ||
                ins.op1.op.find('.') != std::string::npos || !vars.contains(name + "." + ins.op1.op) ||
                getVariable(ins.op1.op).type != VarType::VAR_POINTER) continue;
            const bool reentered = std::any_of(inc.begin(), inc.end(), [&](const Instruction &op) {
                const auto kind = op.instruction;
                if (!((kind >= JMP && kind <= JB) || (kind >= JAE && kind <= JNS) || kind == CALL))
                    return false;
                const auto dest = labels.find(op.op1.op);
                return dest != labels.end() && dest->second.first <= pc;
            });
            if (reentered) continue;
            const auto count = std::stoll(ins.op3.op, nullptr, 0);
            if (count <= 0 || count > 1048576) continue;
            const auto symbol = arm_symbol(*this, ins.op1);
            bool valid = true;
            for (size_t i = 0; i < inc.size() && valid; ++i) {
                if (i == pc) continue;
                const auto &use = inc[i];
                const auto matches = [&](const Operand &arg) {
                    return isVariable(arg.op) && arm_symbol(*this, arg) == symbol;
                };
                if (matches(use.op1)) {
                    /** The allocation may be freed only on straight-line
                     * termination, with no surviving aliases. */
                    size_t next = i + 1;
                    while (next < inc.size() && !entry_points.contains(next) &&
                           inc[next].instruction == FREE) ++next;
                    valid = use.instruction == FREE && next < inc.size() &&
                        (inc[next].instruction == DONE || inc[next].instruction == EXIT);
                }
                if (matches(use.op2) && use.instruction != LOAD && use.instruction != STORE) valid = false;
                if (matches(use.op3) || std::any_of(use.vop.begin(), use.vop.end(), matches)) valid = false;
            }
            if (valid) static_arrays.emplace(symbol, count * 8);
        }
    }
    std::unordered_set<std::string> used_symbols;
    for (const auto &ins : inc) {
        const auto mark = [&](const Operand &arg) {
            if (isVariable(arg.op)) used_symbols.insert(arm_symbol(*this, arg));
        };
        mark(ins.op1); mark(ins.op2); mark(ins.op3);
        for (const auto &arg : ins.vop) mark(arg);
    }
    // Mutable strings may be integer or pointer slots. VAR_STRING symbols
    // hold their bytes inline, so they can supply addresses but are not slots.
    const auto word_slot = [&](const Operand &arg) {
        if (!isVariable(arg.op)) return false;
        const auto &var = getVariable(arg.op);
        return var.obj_name == name &&
            (var.type == VarType::VAR_POINTER || var.type == VarType::VAR_INTEGER) &&
            !static_arrays.contains(arm_symbol(*this, arg));
    };
    const auto slot_name = [&](const Operand &arg) {
        const auto &key = getVariable(arg.op).var_name;
        return std::string_view(key).substr(key.find('.') + 1);
    };
    const std::unordered_set<std::string_view> heap_functions{
        "calloc", "malloc", "strdup", "inttostr", "realtostr", "copy", "insert", "delete"
    };
    const auto return_moves = native::pointer_return_moves(inc, name, [&](const auto &label) {
        return labels.contains(label);
    });
    Operand return_operand;
    return_operand.op = "arg0";
    const auto return_slot = word_slot(return_operand) ? arm_symbol(*this, return_operand) : std::string{};
    std::vector<bool> heap_results(inc.size());
    std::unordered_set<std::string> heap_temps, transfer_temps, owned_slots;
    for (size_t pc = 0; pc < inc.size(); ++pc) {
        const auto &ins = inc[pc];
        if ((ins.instruction != ALLOC && ins.instruction != RETURN) ||
            !word_slot(ins.op1) || !slot_name(ins.op1).starts_with("_tmpptr"))
            continue;
        if (ins.instruction == RETURN &&
            (!pc || entry_points.contains(pc) || inc[pc - 1].instruction != INVOKE ||
             !heap_functions.contains(inc[pc - 1].op1.op)))
            continue;
        heap_results[pc] = true;
        heap_temps.insert(arm_symbol(*this, ins.op1));
    }
    // Propagate potential ownership through the return channel before
    // emission, including wrappers whose only producer is another function.
    for (bool changed = true; changed;) {
        changed = false;
        for (size_t pc = 0; pc < inc.size(); ++pc) {
            const auto &ins = inc[pc];
            if (ins.instruction != MOV || !word_slot(ins.op1) || !word_slot(ins.op2)) continue;
            const auto dest_name = slot_name(ins.op1);
            const auto dest = arm_symbol(*this, ins.op1), source = arm_symbol(*this, ins.op2);
            if (dest == source || dest_name == "rax") continue;
            if (source == return_slot) {
                if (return_moves.capture[pc] && owned_slots.contains(return_slot)) {
                    changed |= heap_temps.insert(dest).second;
                    // A captured result can be overwritten by a later call.
                    changed |= owned_slots.insert(dest).second;
                }
                continue;
            }
            if (dest == return_slot && !return_moves.publish[pc]) continue;
            const bool returning = return_moves.publish[pc] || dest_name.starts_with("__funcret_");
            if (heap_temps.contains(source)) {
                transfer_temps.insert(source);
            } else if (!returning || !owned_slots.contains(source)) {
                continue;
            }
            if (dest_name.starts_with("_tmpptr")) changed |= heap_temps.insert(dest).second;
            changed |= owned_slots.insert(dest).second;
        }
    }
    /** @brief Only place a string in __cstring when all its uses are known
     * reads. Passing it to unknown code or storing its pointer can escape. */
    std::unordered_set<std::string> read_only_strings;
    if (!object) {
        for (const auto &[key, var] : vars)
            if (var.type == VarType::VAR_STRING && !var.var_value.buffer_size)
                read_only_strings.insert(getPlatformSymbolName(getMangledName(key)));
        auto stable_formats = read_only_strings;
        for (const auto &ins : inc) {
            const auto disqualify = [&](const Operand &arg) {
                if (isVariable(arg.op)) stable_formats.erase(arm_symbol(*this, arg));
            };
            if (ins.instruction != PRINT) disqualify(ins.op1);
            disqualify(ins.op2); disqualify(ins.op3);
            for (const auto &arg : ins.vop) disqualify(arg);
        }
        for (const auto &ins : inc) {
            const auto read_parameter = [&](size_t index) {
                if (ins.instruction == PRINT) {
                    if (!index) return true;
                    if (!isVariable(ins.op1.op) || !stable_formats.contains(arm_symbol(*this, ins.op1)))
                        return false;
                    const auto &format = getVariable(ins.op1.op);
                    return format.type == VarType::VAR_STRING && format.var_value.str_value == "%s";
                }
                if (ins.instruction == LOAD) return index == 1;
                if (ins.instruction != INVOKE) return false;
                const auto &fn = ins.op1.op;
                if (fn == "strlen" || fn == "puts" || fn == "create_window" || fn == "load_font" ||
                    fn == "inttostr" || fn == "realtostr" || fn == "mxvk_open_window") return index == 1;
                return (fn == "load_texture" || fn == "strncpy" || fn == "strncat") && index == 2;
            };
            const auto check = [&](const Operand &arg, size_t i) {
                if (isVariable(arg.op) && !read_parameter(i))
                    read_only_strings.erase(arm_symbol(*this, arg));
            };
            check(ins.op1, 0); check(ins.op2, 1); check(ins.op3, 2);
            for (size_t i = 0; i < ins.vop.size(); ++i) check(ins.vop[i], i + 3);
        }
    }
    std::vector<std::pair<std::string, std::string>> streams;
    std::unordered_set<std::string> aligned;
    const bool needs_parity = std::any_of(inc.begin(), inc.end(), [](const Instruction &op) {
        return op.instruction == JP || op.instruction == JNP;
    });
    bool uses_std_module = false;
    for (const auto &ext : external)
        uses_std_module |= ext.module && ext.mod == "std";

    out << ".section __DATA, __data\n";
    for (const auto &[name, variable] : vars) {
        const std::string symbol = getPlatformSymbolName(getMangledName(name));
        if (read_only_strings.contains(symbol)) continue;
        if (is_stream(variable)) {
            if (!used_symbols.contains(symbol)) continue;
            streams.emplace_back(symbol, "___" + variable.var_name + "p");
        }
        if (object && (variable.type == VarType::VAR_INTEGER || variable.type == VarType::VAR_EXTERN ||
                       variable.type == VarType::VAR_BYTE || variable.type == VarType::VAR_FLOAT ||
                       variable.type == VarType::VAR_POINTER || variable.type == VarType::VAR_STRING))
            out << "\t.globl " << symbol << "\n";
        if (variable.type == VarType::VAR_INTEGER || variable.type == VarType::VAR_EXTERN ||
            variable.type == VarType::VAR_FLOAT) {
            aligned.insert(symbol);
            out << "\t.p2align 3\n";
        }
        switch (variable.type) {
        case VarType::VAR_INTEGER:
        case VarType::VAR_EXTERN:
            out << symbol << ": .quad " << (is_stream(variable) ? 0 : variable.var_value.int_value) << "\n";
            break;
        case VarType::VAR_POINTER:
            break;
        case VarType::VAR_BYTE:
            out << symbol << ": .byte " << variable.var_value.int_value << "\n";
            break;
        case VarType::VAR_FLOAT: {
            std::ostringstream value;
            value << std::setprecision(std::numeric_limits<double>::max_digits10)
                  << variable.var_value.float_value;
            out << symbol << ": .double " << value.str() << "\n";
            break;
        }
        case VarType::VAR_STRING:
            if (variable.var_value.buffer_size == 0)
                out << symbol << ": .asciz \"" << escapeNewLines(variable.var_value.str_value) << "\"\n";
            break;
        default:
            break;
        }
    }

    if (!read_only_strings.empty()) {
        out << ".section __TEXT,__cstring,cstring_literals\n";
        for (const auto &[key, var] : vars) {
            const auto symbol = getPlatformSymbolName(getMangledName(key));
            if (read_only_strings.contains(symbol))
                out << symbol << ": .asciz \"" << escapeNewLines(var.var_value.str_value) << "\"\n";
        }
    }
    out << ".section __DATA,__bss\n";
    for (const auto &[name, variable] : vars) {
        const std::string symbol = getPlatformSymbolName(getMangledName(name));
        if (static_arrays.contains(symbol))
            out << "\t.zerofill __DATA,__bss," << symbol << "," << static_arrays.at(symbol) << ",3\n";
        else if (variable.type == VarType::VAR_POINTER) {
            aligned.insert(symbol);
            out << "\t.comm " << symbol << ", 8, 3\n";
        }
        else if (variable.type == VarType::VAR_STRING && variable.var_value.buffer_size > 0)
            out << "\t.comm " << symbol << ", " << variable.var_value.buffer_size << "\n";
        if (owned_slots.contains(symbol) || transfer_temps.contains(symbol))
            out << "\t.zerofill __DATA,__bss," << symbol << "_heap_owned,1,0\n";
    }

    if (!streams.empty())
        out << ".section __DATA,__data\n.arm64_streams_ready: .byte 0\n";
    size_t stream_entries = 0;
    const auto initialize_streams = [&] {
        if (streams.empty()) return;
        const auto done = ".arm64_streams_initialized_" + std::to_string(stream_entries++);
        out << "\tadrp x17, .arm64_streams_ready@PAGE\n"
            << "\tldrb w16, [x17, .arm64_streams_ready@PAGEOFF]\n\tcbnz w16, " << done << "\n";
        for (const auto &[slot, symbol] : streams) {
            out << "\tadrp x16, " << symbol << "@GOTPAGE\n"
                << "\tldr x16, [x16, " << symbol << "@GOTPAGEOFF]\n\tldr x16, [x16]\n";
            emit_address(out, "x17", slot);
            out << "\tstr x16, [x17]\n";
        }
        out << "\tadrp x17, .arm64_streams_ready@PAGE\n\tmov w16, #1\n"
            << "\tstrb w16, [x17, .arm64_streams_ready@PAGEOFF]\n" << done << ":\n";
    };

    out << ".section __TEXT,__text\n";
    std::unordered_set<std::string> declared_externals;
    for (const auto &ext : external) {
        const auto symbol = getPlatformSymbolName(ext.module ? ext.name : ext.mod + "_" + ext.name);
        if (declared_externals.insert(symbol).second)
            out << "\t.extern " << symbol << "\n";
    }

    if (declared_externals.insert("_puts").second) out << "\t.extern _puts\n";

    /** @brief Labels are entry points, including exported procedures. Never consume
     * one in a multi-instruction rewrite unless it is a private diamond arm. */
    std::unordered_set<size_t> entries;
    std::unordered_map<std::string, size_t> references;
    for (const auto &[label, info] : labels)
        entries.insert(info.first);
    bool private_slots = !object;
    for (const auto &op : inc) {
        ++references[op.op1.op];
        if (op.instruction == LEA || op.instruction == STACK_LOAD ||
            op.instruction == STACK_STORE || op.instruction == STACK_SUB)
            private_slots = false;
    }
    auto local_int = [&](const Operand &op) {
        return op.op.find('.') == std::string::npos && isVariable(op.op) &&
               getVariable(op.op).type == VarType::VAR_INTEGER &&
               vars.contains(name + "." + op.op) &&
               !owned_slots.contains(arm_symbol(*this, op)) &&
               !transfer_temps.contains(arm_symbol(*this, op));
    };
    auto plain_range = [&](size_t first, size_t last) {
        for (size_t i = first; i <= last; ++i)
            if (entries.contains(i)) return false;
        return true;
    };
    std::vector<bool> omit(inc.size());
    /** A separate module receives values in its own named slots. Private
     * non-address-taken integers other than the CALL result cannot change. */
    if (private_slots) {
        for (size_t i = 0; i < inc.size(); ++i) {
            if (inc[i].instruction != CALL || inc[i].op1.op.find('.') == std::string::npos ||
                inc[i].op1.op.starts_with(name + "."))
                continue;
            size_t first = i;
            while (first && inc[first-1].instruction == MOV &&
                   inc[first-1].op1.op.find('.') != std::string::npos &&
                   !inc[first-1].op1.op.starts_with(name + "."))
                --first;
            for (size_t j = i + 1; first && j < inc.size(); ++j) {
                const auto &save = inc[--first];
                if (save.instruction != PUSH || inc[j].instruction != POP ||
                    save.op1.op != inc[j].op1.op || !plain_range(first+1, j))
                    break;
                if (save.op1.op != "rax" && local_int(save.op1))
                    omit[first] = omit[j] = true;
            }
        }
    }
    /** @brief Track private slot uses through branches, calls and returns.
     * Ambiguous transfers are barriers. A return can reach every call site
     * of its routine, which keeps the analysis conservative for recursion.
     */
    std::vector<size_t> routine(inc.size());
    std::unordered_set<size_t> starts{0};
    for (const auto &[label, location] : labels)
        if (location.second) starts.insert(location.first);
    for (size_t i = 0, start = 0; i < inc.size(); ++i) {
        if (starts.contains(i)) start = i;
        routine[i] = start;
    }
    const size_t end_code = inc.size();
    const auto branch = [](Inc op) { return (op >= JMP && op <= JB) || (op >= JAE && op <= JNS); };
    const auto destination = [&](size_t i) -> size_t {
        const auto dest = labels.find(inc[i].op1.op);
        return dest == labels.end() ? end_code : dest->second.first;
    };
    const auto defines = [](Inc op) {
        return op == MOV || op == RETURN || op == POP || op == LOAD || op == LEA ||
               op == TO_INT || op == TO_FLOAT || op == ALLOC || op == REALLOC || op == FREE ||
               op == STACK_LOAD || op == GETLINE || op == STRING_PRINT || op == NEG ||
               (op >= ADD && op <= MOD);
    };
    std::unordered_map<size_t, std::unordered_map<std::string, Operand>> call_inputs;
    std::unordered_map<size_t, size_t> saved_until;
    std::unordered_set<size_t> void_entries;
    const auto reads = [&](size_t i, const std::string &slot) {
        const auto &ins = inc[i];
        const auto op = ins.instruction;
        const auto same = [&](const Operand &arg) { return arg.op == slot || arg.op == name + "." + slot; };
        if (const auto forwarded = call_inputs.find(i); forwarded != call_inputs.end())
            for (const auto &[arg, source] : forwarded->second)
                if (same(source)) return true;
        const bool reads_destination = !defines(op) || op == NEG || op == REALLOC || op == FREE ||
            (op >= ADD && op <= MOD && ins.op3.op.empty());
        return (reads_destination && !branch(op) && op != CALL && op != INVOKE && same(ins.op1)) ||
            same(ins.op2) || same(ins.op3) || std::any_of(ins.vop.begin(), ins.vop.end(), same) ||
            (op == RET && slot == "rax" && !void_entries.contains(routine[i]));
    };
    const auto writes = [&](size_t i, const std::string &slot) {
        const auto &ins = inc[i];
        return defines(ins.instruction) && (ins.op1.op == slot || ins.op1.op == name + "." + slot);
    };
    std::unordered_map<size_t, std::vector<size_t>> returns_to;
    std::unordered_map<size_t, std::unordered_set<std::string>> may_write;
    for (auto start : starts) may_write.try_emplace(start);
    for (size_t i = 0; i < inc.size(); ++i) {
        const auto op = inc[i].instruction;
        if (defines(op) && isVariable(inc[i].op1.op))
            may_write[routine[i]].insert(arm_symbol(*this, inc[i].op1));
        if (op == CALL) {
            if (isVariable("rax")) {
                Operand arg;
                arg.op = "rax";
                may_write[routine[i]].insert(arm_symbol(*this, arg));
            }
            if (destination(i) < end_code) returns_to[routine[destination(i)]].push_back(i + 1);
        }
    }
    for (bool change = true; change;) {
        change = false;
        for (size_t i = 0; i < inc.size(); ++i) {
            if (inc[i].instruction != CALL || destination(i) >= end_code) continue;
            const auto callee = routine[destination(i)];
            if (callee == routine[i]) continue;
            auto &caller_writes = may_write[routine[i]];
            for (const auto &symbol : may_write.at(callee))
                change |= caller_writes.insert(symbol).second;
        }
    }
    const auto read_before_write = [&](std::vector<size_t> pending, const std::string &slot,
                                       std::optional<size_t> confined = std::nullopt) {
        std::unordered_set<size_t> visited;
        while (!pending.empty()) {
            const auto i = pending.back();
            pending.pop_back();
            if (i >= end_code || !visited.insert(i).second) continue;
            if (confined && routine[i] != *confined) return true;
            if (omit[i]) {
                pending.push_back(i + 1);
                continue;
            }
            const auto op = inc[i].instruction;
            /** A balanced save carries its input to the continuation. Only
             * a real use inside or after the pair makes that input live. */
            if (saved_until.contains(i) && inc[i].op1.op == slot) {
                pending.push_back(saved_until.at(i) + 1);
                pending.push_back(i + 1);
                continue;
            }
            if (reads(i, slot)) return true;
            if (writes(i, slot) || op == EXIT || op == DONE) continue;
            if (op == RET) {
                if (!confined) {
                    const auto callers = returns_to.find(routine[i]);
                    if (callers == returns_to.end()) return true;
                    pending.insert(pending.end(), callers->second.begin(), callers->second.end());
                }
                continue;
            }
            if (branch(op)) {
                if (destination(i) >= end_code) return true;
                pending.push_back(destination(i));
                if (op == JMP) continue;
            }
            if (op == CALL && !confined && destination(i) < end_code)
                pending.push_back(destination(i));
            if (op != CALL || slot != "rax" || confined) pending.push_back(i + 1);
        }
        return false;
    };

    bool crosses_routines = false;
    for (size_t i = 0; i < end_code; ++i) {
        const auto op = inc[i].instruction;
        if (branch(op) && destination(i) < end_code && routine[i] != routine[destination(i)])
            crosses_routines = true;
        if (i + 1 < end_code && routine[i] != routine[i+1] && op != JMP && op != RET &&
            op != EXIT && op != DONE) crosses_routines = true;
    }
    const auto remove_saves = [&](const std::vector<bool> *eligible = nullptr) {
        if (!private_slots || crosses_routines) return;
        std::vector<size_t> pushes;
        saved_until.clear();
        for (size_t i = 0; i < inc.size(); ++i) {
            const auto &ins = inc[i];
            const auto op = ins.instruction;
            if (entries.contains(i) || branch(op) || op == RET || op == DONE || op == EXIT)
                pushes.clear();
            if (omit[i]) continue;
            if (op == PUSH) pushes.push_back(i);
            if (op != POP || pushes.empty()) continue;
            const auto save = pushes.back();
            pushes.pop_back();
            const auto &slot = ins.op1.op;
            if ((eligible && !(*eligible)[i]) || !local_int(ins.op1) || inc[save].op1.op != slot) continue;
            saved_until.emplace(save, i);
        }
        for (const auto &[save, i] : saved_until) {
            const auto &ins = inc[i];
            const auto &slot = ins.op1.op;
            const auto symbol = arm_symbol(*this, ins.op1);
            bool changed = false;
            for (size_t j = save + 1; j < i && !changed; ++j) {
                if (omit[j]) continue;
                const auto code = inc[j].instruction;
                if (writes(j, slot) || (code == CALL &&
                    (slot == "rax" || (destination(j) < end_code &&
                      may_write.at(routine[destination(j)]).contains(symbol))))) changed = true;
            }
            if (!changed || !read_before_write({i + 1}, slot))
                omit[save] = omit[i] = true;
        }
        saved_until.clear();
    };
    remove_saves();

    /** @brief Assign a fixed outgoing-argument area and save slots when all
     * labels see an empty VM save stack. Preserve the dynamic stack for
     * explicit stack operands and control flow through a nonempty stack.
     */
    std::unordered_map<size_t, ArmFrame> frames{{0, {}}};
    for (const auto &[label, info] : labels)
        if (info.second) frames.try_emplace(info.first);
    /** @brief Share puts selection between frame planning and emission. */
    const auto use_puts = [&](size_t pc) {
        const auto &instruction = inc[pc];
        const auto literal = [&](const Operand &arg, std::string_view text) {
            return isVariable(arg.op) && read_only_strings.contains(arm_symbol(*this, arg)) &&
                getVariable(arg.op).var_value.str_value == text;
        };
        return instruction.instruction == PRINT && pc + 1 < inc.size() && !entries.contains(pc + 1) &&
            literal(instruction.op1, "%s") && isVariable(instruction.op2.op) &&
            getVariable(instruction.op2.op).type == VarType::VAR_STRING &&
            instruction.op3.op.empty() && instruction.vop.empty() &&
            inc[pc + 1].instruction == PRINT && literal(inc[pc + 1].op1, "\n") &&
            inc[pc + 1].op2.op.empty() && inc[pc + 1].op3.op.empty() && inc[pc + 1].vop.empty();
    };
    std::vector<size_t> frame_owner(inc.size()), stack_slot(inc.size());
    size_t owner = 0, depth = 0;
    for (size_t pc = 0; pc < inc.size(); ++pc) {
        if (frames.contains(pc) && pc != owner) {
            if (depth) frames.at(owner).fixed = false;
            owner = pc;
            depth = 0;
        }
        frame_owner[pc] = owner;
        auto &frame = frames.at(owner);
        const auto &ins = inc[pc];
        const auto op = ins.instruction;
        const auto jump = (op >= JMP && op <= JB) || (op >= JAE && op <= JNS);
        if (op == STACK_SUB || op == STACK_LOAD || op == STACK_STORE ||
            (depth && (jump || entries.contains(pc) || op == RET || op == DONE || op == EXIT)))
            frame.fixed = false;
        if (op == PUSH && !omit[pc]) {
            stack_slot[pc] = depth * 8;
            frame.saves = std::max(frame.saves, ++depth * 8);
        } else if (op == POP && !omit[pc]) {
            if (!depth) frame.fixed = false;
            else stack_slot[pc] = --depth * 8;
        }
        if ((op == PRINT && !use_puts(pc)) || op == STRING_PRINT || op == INVOKE) {
            size_t count = !ins.op2.op.empty() + !ins.op3.op.empty();
            count += std::count_if(ins.vop.begin(), ins.vop.end(), [](const Operand &arg) {
                return !arg.op.empty();
            });
            if (op == STRING_PRINT && count) --count;
            /** Each fixed register bank holds eight arguments. Unnamed
             * Darwin arguments start on the stack after the named prefix. */
            if (op == INVOKE) count -= std::min(count, variadic_prefix(ins.op1.op).value_or(8));
            frame.outgoing = std::max(frame.outgoing, count * 8);
        }
        frame.uses_x19 |= needs_parity ||
            (op == EXIT && !object && uses_std_module && ins.op1.type != OperandType::OP_CONSTANT);
    }
    if (depth) frames.at(owner).fixed = false;
    /** Cross-frame jumps or fallthrough require a shared stack layout. */
    bool cross_frame = false;
    const bool indexed_stack = std::any_of(inc.begin(), inc.end(), [](const Instruction &ins) {
        return ins.instruction == STACK_LOAD || ins.instruction == STACK_STORE || ins.instruction == STACK_SUB;
    });
    for (size_t pc = 0; pc < inc.size(); ++pc) {
        const auto op = inc[pc].instruction;
        const auto jump = (op >= JMP && op <= JB) || (op >= JAE && op <= JNS);
        if (jump) {
            const auto dest = labels.find(inc[pc].op1.op);
            if (dest != labels.end() && dest->second.first < inc.size() &&
                frame_owner[pc] != frame_owner[dest->second.first]) cross_frame = true;
        }
        if (pc + 1 < inc.size() && frame_owner[pc] != frame_owner[pc + 1] &&
            op != JMP && op != RET && op != EXIT && op != DONE) cross_frame = true;
    }
    for (auto &[entry, frame] : frames) {
        if (cross_frame || indexed_stack || frame.size() > 4080) frame.fixed = false;
        if (!frame.fixed) frame.outgoing = frame.saves = 0;
        if (cross_frame || indexed_stack) frame.uses_x19 = true;
    }

    /** @brief Privatize initialized integer locals in nonrecursive functions.
     * Function prefixes alone are insufficient: verify every use is in the
     * same frame and the first write is on its unconditional entry path.
     */
    std::unordered_map<std::string, unsigned> registers;
    std::unordered_set<std::string> local_slots;
    std::unordered_map<size_t, std::vector<Operand>> native_parameters;
    const native::IntegerFlow flow(*this);
    size_t reserved = 0;
    std::vector<std::pair<unsigned, int64_t>> main_initializers;
    if (private_slots && !cross_frame) {
        std::unordered_map<size_t, std::string> function_names;
        for (const auto &[label, location] : labels)
            if (location.first && location.second && (label.starts_with("PROC_") || label.starts_with("FUNC_")))
                function_names.emplace(location.first, label.substr(5) + "_");
        std::unordered_map<size_t, std::vector<size_t>> calls;
        std::unordered_map<std::string, std::vector<size_t>> uses;
        for (size_t pc = 0; pc < inc.size(); ++pc) {
            const auto &ins = inc[pc];
            const auto record = [&](const Operand &arg) {
                if (local_int(arg)) uses[arg.op].push_back(pc);
                else if (isVariable(arg.op)) uses[arm_symbol(*this, arg)].push_back(pc);
            };
            record(ins.op1); record(ins.op2); record(ins.op3);
            for (const auto &arg : ins.vop) record(arg);
            if (ins.instruction == CALL && labels.contains(ins.op1.op))
                calls[frame_owner[pc]].push_back(labels.at(ins.op1.op).first);
        }
        const auto weights = native::register_weights(*this, 0, inc.size());
        // Promote private loop values in main when the call graph excludes
        // access through named slots, or when main is the only frame.
        if (flow.available() || (objects.empty() && frames.size() == 1 &&
            std::none_of(labels.begin(), labels.end(), [](const auto &item) { return item.second.second; }) &&
            std::none_of(inc.begin(), inc.end(), [](const auto &ins) { return ins.instruction == CALL; })))
            function_names.emplace(0, "");
        for (const auto &[entry, prefix] : function_names) {
            if (entry >= inc.size() || !frames.at(entry).fixed) continue;
            std::vector<size_t> pending(calls[entry]);
            std::unordered_set<size_t> visited;
            bool recursive = false;
            while (!pending.empty() && !recursive) {
                const auto next = pending.back();
                pending.pop_back();
                recursive = next == entry;
                if (visited.insert(next).second)
                    pending.insert(pending.end(), calls[next].begin(), calls[next].end());
            }
            if (recursive) continue;
            // Rank direct register parameters first, then weighted frequency.
            std::vector<std::tuple<bool, size_t, std::string>> candidates;
            for (const auto &[slot, use] : uses) {
                if (!slot.starts_with(prefix) || (entry && use.size() < 2) ||
                    !std::all_of(use.begin(), use.end(), [&](size_t i) { return frame_owner[i] == entry; }))
                    continue;
                const auto &arg = inc[use.front()].op1;
                Operand local;
                local.op = slot;
                if (!local_int(local) || getVariable(slot).is_global || slot == "rax") continue;
                if (!entry && frames.size() > 1 && !flow.tracked(slot)) continue;
                if (entry && read_before_write({entry}, slot, entry)) continue;
                const auto symbol = arm_symbol(*this, local);
                if (!uses.contains(symbol)) {
                    const bool parameter = entry && inc[use.front()].instruction == MOV &&
                        arg.op == slot && inc[use.front()].op2.op.starts_with("r") &&
                        plain_range(entry + 1, use.front());
                    size_t score = 0;
                    for (const auto pc : use)
                        score += weights[pc];
                    if (!entry && score == use.size() && !(score >= 2 && flow.temporary(slot))) continue;
                    local_slots.insert(symbol);
                    candidates.emplace_back(parameter, score, slot);
                }
            }
            std::sort(candidates.rbegin(), candidates.rend());
            auto &allocated = frames.at(entry).registers;
            std::unordered_set<unsigned> paired;
            for (const auto &[parameter, score, slot] : candidates) {
                Operand local;
                local.op = slot;
                const auto symbol = arm_symbol(*this, local);
                unsigned reg;
                const auto source = entry ? std::string{} : flow.copy_source(*this, slot);
                if (!source.empty()) {
                    Operand from;
                    from.op = source;
                    auto it = registers.find(arm_symbol(*this, from));
                    if (it != registers.end() && (it->second >= 20 || flow.temporary(slot)) &&
                        paired.insert(it->second).second) {
                        registers.emplace(symbol, it->second);
                        continue;
                    }
                }
                if (!entry && flow.temporary(slot) && reserved < 2) {
                    // Reserve the high end of the local scratch bank across
                    // blocks. A value live through BL always needs x20-x28.
                    reg = 15 - reserved++;
                } else {
                    if (allocated.size() == 9) continue;
                    reg = 20 + allocated.size();
                    allocated.emplace(symbol, reg);
                }
                registers.emplace(symbol, reg);
                if (!entry && flow.live_on_entry(slot))
                    main_initializers.emplace_back(reg, getVariable(slot).var_value.int_value);
            }
            if (!entry) continue;
            /** Keep the exported slot-ABI entry for external callers. Local
             * calls enter after that shim with the inputs already in x0-x7. */
            if (std::count_if(labels.begin(), labels.end(), [&](const auto &item) {
                    return item.second.first == entry;
                }) != 1) continue;
            std::vector<Operand> parameters;
            for (size_t pc = entry; pc < inc.size() && parameters.size() < 8; ++pc) {
                const auto &ins = inc[pc];
                if (frame_owner[pc] != entry || (pc != entry && entries.contains(pc)) ||
                    ins.instruction != MOV || !local_int(ins.op2) ||
                    !allocated.contains(arm_symbol(*this, ins.op1))) break;
                const auto &arg = ins.op2.op;
                if (arg != "rbx" && arg != "rcx" && arg != "rdx" && arg != "rsi" && arg != "rdi" &&
                    arg != "r8" && arg != "r9" && arg != "r10" && arg != "r11") break;
                parameters.push_back(ins.op2);
            }
            if (!parameters.empty()) native_parameters.emplace(entry, std::move(parameters));
        }
    }

    /** @brief Forward a call setup assignment only when neither the
     * callee nor any continuation needs its value in the VM slot. */
    if (private_slots && !cross_frame) {
        for (size_t call = 0; call < inc.size(); ++call) {
            const auto &ins = inc[call];
            const auto dest = destination(call);
            const bool internal = ins.instruction == CALL && native_parameters.contains(dest);
            if (!internal && ins.instruction != INVOKE) continue;
            std::unordered_set<std::string> arguments;
            if (internal) {
                for (const auto &arg : native_parameters.at(dest)) arguments.insert(arg.op);
            } else {
                arguments.insert(ins.op2.op);
                arguments.insert(ins.op3.op);
                for (const auto &arg : ins.vop) arguments.insert(arg.op);
            }
            std::unordered_set<std::string> modified;
            std::vector<size_t> unused_stores;
            for (size_t i = call; i > 0 && !entries.contains(i);) {
                const auto &setup = inc[--i];
                if (omit[i]) continue;
                if (setup.instruction != MOV || !local_int(setup.op1) ||
                    !(local_int(setup.op2) || setup.op2.type == OperandType::OP_CONSTANT))
                    break;
                const auto &slot = setup.op1.op;
                const bool last = modified.insert(slot).second;
                if (!last || !arguments.contains(slot) || modified.contains(setup.op2.op)) continue;
                bool consumed = false;
                for (size_t j = i + 1; j < call; ++j)
                    if (!omit[j] && reads(j, slot)) consumed = true;
                if (consumed) continue;
                std::vector<size_t> live{call + 1};
                if (internal) live.push_back(dest + native_parameters.at(dest).size());
                if (!read_before_write(std::move(live), slot)) unused_stores.push_back(i);
                call_inputs[call].emplace(slot, setup.op2);
            }
            for (auto i : unused_stores) omit[i] = true;
        }
    }
    const auto call_input = [&](size_t pc, const Operand &arg) -> const Operand & {
        const auto found = call_inputs.find(pc);
        if (found != call_inputs.end()) {
            const auto input = found->second.find(arg.op);
            if (input != found->second.end()) return input->second;
        }
        return arg;
    };

    std::vector<bool> fixed_slots(inc.size());
    for (size_t i = 0; i < inc.size(); ++i) fixed_slots[i] = frames.at(frame_owner[i]).fixed;
    remove_saves(&fixed_slots);
    /** @brief Repack surviving saves after argument forwarding. */
    depth = 0;
    for (auto &[entry, frame] : frames)
        if (frame.fixed) frame.saves = 0;
    for (size_t i = 0; i < end_code; ++i) {
        auto &frame = frames.at(frame_owner[i]);
        if (omit[i] || !frame.fixed) continue;
        if (inc[i].instruction == PUSH) {
            stack_slot[i] = depth * 8;
            frame.saves = std::max(frame.saves, ++depth * 8);
        } else if (inc[i].instruction == POP) stack_slot[i] = --depth * 8;
    }

    /** @brief Elide implicit procedure results only if no caller observes
     * them. Propagate result demand through chains of returning procedures. */
    std::unordered_set<size_t> direct_results;
    if (private_slots && !cross_frame && isVariable("rax") &&
        getVariable("rax").type == VarType::VAR_INTEGER) {
        for (const auto &[label, location] : labels)
            if (location.second && label.starts_with("PROC_") && returns_to.contains(location.first))
                void_entries.insert(location.first);
        for (bool change = true; change;) {
            change = false;
            for (const auto &[entry, callers] : returns_to)
                if (void_entries.contains(entry) && read_before_write(callers, "rax")) {
                    void_entries.erase(entry);
                    change = true;
                }
        }
        /** Each predecessor must materialize the result immediately before
         * the common exit. Reject aliases, other uses and alternate entries. */
        for (const auto &[label, location] : labels) {
            if (!location.second || !label.starts_with("FUNC_")) continue;
            const auto suffix = label.substr(5);
            const auto end = "FUNC_END_" + suffix;
            if (!labels.contains(end)) continue;
            const auto last = labels.at(end).first;
            const auto slot = "__funcret_" + suffix;
            if (labels.at(end).second || last <= location.first || last + 1 >= end_code || routine[last] != location.first ||
                inc[last].instruction != MOV || inc[last].op1.op != "rax" ||
                inc[last].op2.op != slot || !local_int(inc[last].op2) ||
                inc[last+1].instruction != RET || entries.contains(last+1)) continue;
            const auto assigns = [&](size_t j) {
                return j >= location.first && j < last && inc[j].instruction == MOV &&
                    inc[j].op1.op == slot && inc[j].op2.type == OperandType::OP_CONSTANT;
            };
            bool valid = assigns(last-1);
            for (size_t j = 0; valid && j < end_code; ++j) {
                if ((reads(j, slot) && j != last) || (writes(j, slot) && !assigns(j))) valid = false;
                if (valid && (branch(inc[j].instruction) || inc[j].instruction == CALL) && destination(j) == last)
                    valid = j && assigns(j-1) && inc[j].instruction == JMP && !entries.contains(j);
            }
            if (!valid) continue;
            for (size_t j = location.first; j < last; ++j)
                if (assigns(j)) direct_results.insert(j);
            omit[last] = true;
            direct_results.insert(last+1);
        }
    }

    /** @brief The value restored from a fixed slot is still in that slot
     * when the next operation immediately saves the same variable again. */
    std::unordered_set<size_t> reused_saves;
    for (size_t pc = 1; pc < inc.size(); ++pc) {
        if (inc[pc].instruction != PUSH || inc[pc - 1].instruction != POP ||
            !frames.at(frame_owner[pc]).fixed) continue;
        std::unordered_set<std::string> restored;
        for (size_t count = 0; count < pc && pc + count < inc.size(); ++count) {
            const size_t save = pc + count, restore = pc - count - 1;
            if (entries.contains(save) || (count && entries.contains(save - 1)) ||
                (count && entries.contains(restore + 1)) ||
                frame_owner[save] != frame_owner[restore] || omit[save] || omit[restore] ||
                inc[save].instruction != PUSH || inc[restore].instruction != POP ||
                inc[save].op1.op != inc[restore].op1.op || stack_slot[save] != stack_slot[restore] ||
                !local_int(inc[save].op1) || !restored.insert(inc[save].op1.op).second) break;
            reused_saves.insert(save);
        }
    }

    if (!object) {
        out << "\t.globl _main\n_main:\n";
        emit_prologue(out, frames.at(0));
        initialize_streams();
        if (uses_std_module)
            out << "\tbl _set_program_args\n";
        for (const auto &[reg, value] : main_initializers)
            emit_imm(out, "x" + std::to_string(reg), std::to_string(value));
    }

    /** @brief Pack consecutive, balanced scalar saves immediately surrounding an
     * MXVM procedure call. Preserve reverse restore order. Values are raw
     * 64-bit words, including doubles. Leave indexed VM stack frames alone. */
    struct SpillGroup { size_t count = 0; bool restore = false; };
    std::unordered_map<size_t, SpillGroup> groups;
    if (std::none_of(inc.begin(), inc.end(), [](const Instruction &op) {
            return op.instruction == STACK_LOAD || op.instruction == STACK_STORE ||
                   op.instruction == STACK_SUB;
        })) {
        for (size_t i = 0; i < inc.size(); ++i) {
            if (inc[i].instruction != CALL || !labels.contains(inc[i].op1.op) ||
                frames.at(frame_owner[i]).fixed) continue;
            size_t count = 0;
            while (count < 62 && count < i && i+count+1 < inc.size()) {
                const size_t left = i-count-1, right = i+count+1;
                const auto &slot = inc[left].op1;
                if (omit[left] || omit[right] || inc[left].instruction != PUSH ||
                    inc[right].instruction != POP || slot.op != inc[right].op1.op ||
                    !plain_range(left+1, right) || slot.op.find('.') != std::string::npos ||
                    !vars.contains(name + "." + slot.op) ||
                    owned_slots.contains(arm_symbol(*this, slot))) break;
                const auto type = getVariable(slot.op).type;
                if (type != VarType::VAR_INTEGER && type != VarType::VAR_FLOAT) break;
                ++count;
            }
            if (count >= 2) {
                groups[i-count] = {count, false};
                groups[i+1] = {count, true};
            }
        }
    }
    const auto immediate_static_store = [&](const Instruction &ins) {
        if (ins.instruction != STORE || !isVariable(ins.op2.op) ||
            !static_arrays.contains(arm_symbol(*this, ins.op2)) ||
            (!ins.vop.empty() && ins.vop.front().op != "8") ||
            (isVariable(ins.op1.op) && getVariable(ins.op1.op).type == VarType::VAR_BYTE))
            return false;
        if (ins.op3.op.empty()) return true;
        if (ins.op3.type != OperandType::OP_CONSTANT) return false;
        const auto index = std::stoll(ins.op3.op, nullptr, 0);
        return index >= 0 && index <= 4095;
    };
    const auto index_address = [&](const Instruction &ins, unsigned scale) -> std::string {
        const auto &index = ins.op3;
        if (index.op.empty() || (index.type == OperandType::OP_CONSTANT && index.op == "0"))
            return "[x0]";
        const auto *stride = ins.vop.empty() || ins.vop.front().op.empty() ? nullptr : &ins.vop.front();
        const bool constant = !stride || stride->type == OperandType::OP_CONSTANT;
        const auto bytes = !stride ? 8 : constant ? std::stoll(stride->op, nullptr, 0) : 0;
        if (constant && bytes > 0 && index.type == OperandType::OP_CONSTANT) {
            const auto offset = std::stoll(index.op, nullptr, 0);
            if (offset >= 0 && offset <= (4095LL << scale) / bytes &&
                (offset * bytes) % (1LL << scale) == 0)
                return "[x0, #" + std::to_string(offset * bytes) + "]";
        }
        emit_load(*this, out, "x1", index);
        const auto shift = !stride ? 3u : constant ? stride_shift(*stride) : 99u;
        if (shift == 0 || shift == scale)
            return shift == 0 ? "[x0, x1]" : "[x0, x1, lsl #" + std::to_string(shift) + "]";
        if (shift != 99)
            out << "\tadd x0, x0, x1, lsl #" << shift << "\n";
        else {
            emit_load(*this, out, "x3", *stride);
            out << "\tmadd x0, x1, x3, x0\n";
        }
        return "[x0]";
    };
    size_t heap_cleanup_label = 0;
    const auto store_ownership = [&](const std::string &slot, const char *flag) {
        emit_address(out, "x16", slot + "_heap_owned");
        out << "\tstrb " << flag << ", [x16]\n";
    };
    const auto release_owned = [&](const std::string &slot, std::string_view value = {}) {
        const auto skip = ".arm64_heap_release_" + std::to_string(heap_cleanup_label++);
        emit_address(out, "x16", slot + "_heap_owned");
        out << "\tldrb w17, [x16]\n\tcbz w17, " << skip << "\n";
        // VM moves can appear between a compare and its conditional branch.
        out << "\tmrs x17, nzcv\n";
        if (value.empty()) out << "\tstr x17, [sp, #-16]!\n";
        else out << "\tstp x17, " << value << ", [sp, #-16]!\n";
        emit_address(out, "x16", slot);
        out << "\tldr x0, [x16]\n\tbl _free\n";
        if (value.empty()) out << "\tldr x17, [sp], #16\n";
        else out << "\tldp x17, " << value << ", [sp], #16\n";
        out << "\tmsr nzcv, x17\n";
        emit_address(out, "x16", slot);
        out << "\tstr xzr, [x16]\n";
        store_ownership(slot, "wzr");
        out << skip << ":\n";
    };
    const auto store_assignment = [&](const std::string &reg, const Operand &dest,
                                      bool heap_result = false) {
        const auto slot = arm_symbol(*this, dest);
        const bool owns_value = owned_slots.contains(slot);
        if (owns_value) release_owned(slot, reg == "xzr" ? std::string_view{} : reg);
        emit_store(*this, out, reg, dest);
        if (owns_value || transfer_temps.contains(slot)) {
            if (heap_result) out << "\tmov w17, #1\n";
            store_ownership(slot, heap_result ? "w17" : "wzr");
        }
    };
    const auto release_program_slots = [&] {
        for (const auto &slot : owned_slots) release_owned(slot);
    };
    bool done_found = false, needs_bounds_trap = false;
    for (size_t pc = 0; pc < inc.size(); ++pc) {
        const Instruction &instruction = inc[pc];
        const auto &frame = frames.at(frame_owner[pc]);
        for (const auto &[label, info] : labels) {
            if (info.first != static_cast<uint64_t>(pc))
                continue;
            if (info.second) {
                out << "\t.globl " << getPlatformSymbolName(name + "_" + label) << "\n"
                    << getPlatformSymbolName(name + "_" + label) << ":\n";
                const auto native_entry = native_parameters.find(pc);
                if (native_entry != native_parameters.end()) {
                    const auto &args = native_entry->second;
                    for (size_t index = 0; index < args.size(); ++index)
                        emit_load(*this, out, "x" + std::to_string(index), args[index]);
                    out << ".arm64_native_entry_" << pc << ":\n";
                    emit_prologue(out, frame);
                    for (size_t index = 0; index < args.size(); ++index) {
                        const auto symbol = arm_symbol(*this, inc[pc + index].op1);
                        out << "\tmov x" << frame.registers.at(symbol) << ", x" << index << "\n";
                    }
                } else {
                    emit_prologue(out, frame);
                }
                if (object) initialize_streams();
            } else {
                out << "." << label << ":\n";
            }
        }

        if (const auto native_entry = native_parameters.find(pc); native_entry != native_parameters.end()) {
            pc += native_entry->second.size() - 1;
            continue;
        }
        if (omit[pc] || reused_saves.contains(pc)) continue;
        if (direct_results.contains(pc) && instruction.instruction == MOV) {
            emit_load(*this, out, "x0", instruction.op2);
            continue;
        }
        if (instruction.instruction == DONE && pc && inc[pc-1].instruction == EXIT &&
            !entries.contains(pc)) {
            done_found = true;
            continue;
        }
        if (!needs_parity && pc + 5 < inc.size() && instruction.instruction == CMP && instruction.op2.op == "0" &&
            local_int(instruction.op1) && inc[pc + 1].instruction == JL &&
            inc[pc + 2].instruction == CMP && inc[pc + 2].op1.op == instruction.op1.op &&
            inc[pc + 2].op2.type == OperandType::OP_CONSTANT && inc[pc + 3].instruction == JLE &&
            inc[pc + 4].instruction == EXIT && inc[pc + 4].op1.op == "1" &&
            plain_range(pc + 1, pc + 3)) {
            const auto failure = labels.find(inc[pc + 1].op1.op);
            const auto success = labels.find(inc[pc + 3].op1.op);
            const auto max = std::stoll(inc[pc + 2].op2.op, nullptr, 0);
            if (max >= 0 && failure != labels.end() && success != labels.end() &&
                failure->first.starts_with("IDX_OOB_") && success->first.starts_with("IDX_OK_") &&
                failure->second.first == pc + 4 && !failure->second.second &&
                success->second.first == pc + 5 && !success->second.second &&
                references[failure->first] == 1 &&
                std::count_if(labels.begin(), labels.end(), [&](const auto &entry) {
                    return entry.second.first == pc + 4;
                }) == 1) {
                emit_load(*this, out, "x0", instruction.op1);
                if (max <= 4095) out << "\tcmp x0, #" << max << "\n";
                else {
                    emit_imm(out, "x1", inc[pc + 2].op2.op);
                    out << "\tcmp x0, x1\n";
                }
                out << "\tb.hi .arm64_bounds_trap\n";
                needs_bounds_trap = true;
                pc += 4;
                continue;
            }
        }
        /** @brief Collapse a single-entry branch diamond assigning opposite booleans. */
        if (pc + 4 < inc.size() && (instruction.instruction == JE || instruction.instruction == JNE) &&
            inc[pc+1].instruction == MOV && inc[pc+2].instruction == JMP &&
            inc[pc+3].instruction == MOV && plain_range(pc+1, pc+2)) {
            const auto &a = inc[pc+1], &b = inc[pc+3];
            const auto arm = labels.find(instruction.op1.op);
            const auto end = labels.find(inc[pc+2].op1.op);
            if (arm != labels.end() && arm->second.first == pc+3 && !arm->second.second &&
                references[arm->first] == 1 && end != labels.end() && end->second.first == pc+4 &&
                a.op1.op == b.op1.op && local_int(a.op1) &&
                ((a.op2.op == "0" && b.op2.op == "1") || (a.op2.op == "1" && b.op2.op == "0")) &&
                std::count_if(labels.begin(), labels.end(), [&](const auto &item) {
                    return item.second.first == pc+3;
                }) == 1) {
                const bool eq = (instruction.instruction == JE) == (b.op2.op == "1");
                out << "\tcset x0, " << (eq ? "eq" : "ne") << "\n";
                if (!direct_results.contains(pc+1)) store_assignment("x0", a.op1);
                pc += 3;
                continue;
            }
        }
        /** Reuse the quotient when adjacent div and mod consume the same value. */
        if (pc + 3 < inc.size() && instruction.instruction == MOV &&
            inc[pc + 1].instruction == DIV && inc[pc + 2].instruction == MOV &&
            inc[pc + 3].instruction == MOD && plain_range(pc + 1, pc + 3)) {
            const auto &div = inc[pc + 1], &reload = inc[pc + 2], &mod = inc[pc + 3];
            const auto &q = instruction.op1, &n = instruction.op2, &rem = reload.op1;
            if (local_int(q) && local_int(n) && local_int(rem) &&
                n.op != q.op && n.op != rem.op && q.op != rem.op && reload.op2.op == n.op &&
                div.op1.op == q.op && mod.op1.op == rem.op && div.op3.op.empty() && mod.op3.op.empty() &&
                div.op2.type == OperandType::OP_CONSTANT && div.op2.op == mod.op2.op) {
                emit_load(*this, out, "x2", n);
                emit_load(*this, out, "x1", div.op2);
                out << "\tsdiv x0, x2, x1\n";
                store_assignment("x0", q);
                out << "\tmsub x0, x0, x1, x2\n";
                store_assignment("x0", rem);
                pc += 3;
                continue;
            }
        }
        /** @brief Reuse a quotient across a saved copy of the numerator. */
        if (pc + 4 < inc.size() && instruction.instruction == MOV &&
            inc[pc + 1].instruction == DIV && inc[pc + 2].instruction == MOV &&
            inc[pc + 3].instruction == MOV && inc[pc + 4].instruction == MOD &&
            plain_range(pc + 1, pc + 4)) {
            const auto &saved = instruction.op1, &value = instruction.op2;
            const auto &div = inc[pc + 1], &q = inc[pc + 2], &reload = inc[pc + 3], &mod = inc[pc + 4];
            if (local_int(saved) && local_int(value) && local_int(q.op1) &&
                saved.op != value.op && q.op1.op != saved.op && q.op1.op != value.op &&
                div.op1.op == value.op && q.op2.op == value.op && reload.op1.op == value.op &&
                reload.op2.op == saved.op && mod.op1.op == value.op &&
                div.op2.type == OperandType::OP_CONSTANT && div.op2.op == mod.op2.op &&
                div.op3.op.empty() && mod.op3.op.empty()) {
                emit_load(*this, out, "x2", value);
                store_assignment("x2", saved);
                emit_load(*this, out, "x1", div.op2);
                out << "\tsdiv x0, x2, x1\n";
                store_assignment("x0", q.op1);
                out << "\tmsub x0, x0, x1, x2\n";
                store_assignment("x0", value);
                pc += 4;
                continue;
            }
        }
        /** @brief t = n; t /= k; q = t; t = n; t %= k. The quotient
         * remains in x0 across the two stores (only x16 is scratch). */
        if (pc + 4 < inc.size() && instruction.instruction == MOV &&
            inc[pc+1].instruction == DIV && inc[pc+2].instruction == MOV &&
            inc[pc+3].instruction == MOV && inc[pc+4].instruction == MOD &&
            plain_range(pc+1, pc+4)) {
            const auto &t = instruction.op1, &n = instruction.op2;
            const auto &div = inc[pc+1], &q = inc[pc+2], &reload = inc[pc+3], &mod = inc[pc+4];
            if (local_int(t) && local_int(n) && local_int(q.op1) &&
                n.op != t.op && n.op != q.op1.op && div.op1.op == t.op &&
                q.op2.op == t.op && reload.op1.op == t.op && reload.op2.op == n.op &&
                mod.op1.op == t.op && div.op3.op.empty() && mod.op3.op.empty() &&
                div.op2.type == OperandType::OP_CONSTANT && div.op2.op == mod.op2.op) {
                emit_load(*this, out, "x2", n);
                emit_load(*this, out, "x1", div.op2);
                out << "\tsdiv x0, x2, x1\n";
                store_assignment("x0", q.op1);
                out << "\tmsub x0, x0, x1, x2\n";
                store_assignment("x0", t);
                pc += 4;
                continue;
            }
        }
        if (instruction.instruction == MUL && pc + 1 < inc.size() && !entries.contains(pc + 1) &&
            local_int(instruction.op1)) {
            const auto &add = inc[pc + 1];
            const auto &source = instruction.op3.op.empty() ? instruction.op1 : instruction.op2;
            const auto &factor = instruction.op3.op.empty() ? instruction.op2 : instruction.op3;
            if (add.instruction == ADD && add.op1.op == instruction.op1.op && add.op3.op.empty() &&
                add.op2.op != instruction.op1.op && (local_int(add.op2) || add.op2.type == OperandType::OP_CONSTANT)) {
                emit_load(*this, out, "x0", source);
                emit_load(*this, out, "x1", factor);
                emit_load(*this, out, "x2", add.op2);
                out << "\tmadd x0, x0, x1, x2\n";
                store_assignment("x0", add.op1);
                ++pc;
                continue;
            }
        }
        if (auto group = groups.find(pc); group != groups.end()) {
            const auto [count, restore] = group->second;
            const size_t bytes = (count*8 + 15) & ~size_t(15);
            /** @brief Layout follows pop order. Fold allocation into the first STP
             * and release into the last LDP when there is a single pair. */
            if (!restore && count > 2) adjust_stack(out, "sub", bytes);
            for (size_t k = 0; k < count;) {
                const bool pair = count-k >= 2;
                const size_t offset = (restore ? k : count-k-(pair ? 2 : 1))*8;
                const auto &first = inc[pc+k].op1;
                if (restore) {
                    if (count == 2) out << "\tldp x1, x0, [sp], #16\n";
                    else out << (pair ? "\tldp x1, x0" : "\tldr x0") << ", [sp, #" << offset << "]\n";
                    store_assignment(pair ? "x1" : "x0", first);
                    if (pair) store_assignment("x0", inc[pc+k+1].op1);
                } else {
                    emit_load(*this, out, "x0", first);
                    if (pair) emit_load(*this, out, "x1", inc[pc+k+1].op1);
                    if (count == 2) out << "\tstp x1, x0, [sp, #-16]!\n";
                    else out << (pair ? "\tstp x1, x0" : "\tstr x0") << ", [sp, #" << offset << "]\n";
                }
                k += pair ? 2 : 1;
            }
            if (restore && count > 2) adjust_stack(out, "add", bytes);
            pc += count-1;
            continue;
        }
        switch (instruction.instruction) {
        case MOV: {
            if (!isVariable(instruction.op1.op))
                throw mx::Exception("ARM64: MOV destination must be a variable");
            const auto slot = arm_symbol(*this, instruction.op1);
            const auto source = isVariable(instruction.op2.op)
                ? arm_symbol(*this, instruction.op2) : std::string{};
            if (source == slot && (owned_slots.contains(slot) || transfer_temps.contains(slot))) break;
            if (owned_slots.contains(slot) && !source.empty() &&
                getVariable(instruction.op2.op).type != VarType::VAR_FLOAT) {
                emit_load(*this, out, "x0", instruction.op2);
                const auto assign = ".arm64_heap_assign_" + std::to_string(pc);
                const auto done = ".arm64_heap_transfer_" + std::to_string(pc);
                // A borrowed result can refer to the buffer the destination
                // already owns, as in s := identity(s).
                emit_address(out, "x16", slot + "_heap_owned");
                out << "\tldrb w17, [x16]\n\tcbz w17, " << assign << "\n";
                emit_address(out, "x16", slot);
                out << "\tldr x17, [x16]\n\teor x17, x17, x0\n\tcbz x17, " << done << "\n"
                    << assign << ":\n";
                release_owned(slot, "x0");
                emit_store(*this, out, "x0", instruction.op1);

                const bool returning = return_moves.publish[pc] || slot_name(instruction.op1).starts_with("__funcret_");
                const bool transfer = source == return_slot
                    ? return_moves.capture[pc] && owned_slots.contains(source)
                    : (slot != return_slot || returning) &&
                        (transfer_temps.contains(source) || (returning && owned_slots.contains(source)));
                if (transfer) {
                    emit_address(out, "x16", source + "_heap_owned");
                    out << "\tldrb w17, [x16]\n\tstrb wzr, [x16]\n";
                    store_ownership(slot, "w17");
                    out << "\tcbz w17, " << done << "\n";
                    emit_store(*this, out, "xzr", instruction.op2);
                } else {
                    store_ownership(slot, "wzr");
                }
                out << done << ":\n";
                break;
            }
            if (instruction.op2.type == OperandType::OP_CONSTANT && instruction.op2.op == "0" &&
                getVariable(instruction.op1.op).type != VarType::VAR_FLOAT) {
                store_assignment("xzr", instruction.op1);
                break;
            }
            if (getVariable(instruction.op1.op).type == VarType::VAR_FLOAT) {
                if (!isVariable(instruction.op2.op) || getVariable(instruction.op2.op).type == VarType::VAR_FLOAT)
                    emit_float_load(*this, out, "d0", instruction.op2);
                else {
                    emit_load(*this, out, "x0", instruction.op2);
                    out << "\tscvtf d0, x0\n";
                }
                emit_float_store(*this, out, "d0", instruction.op1);
                break;
            }
            if (isVariable(instruction.op2.op) && getVariable(instruction.op2.op).type == VarType::VAR_FLOAT) {
                emit_float_load(*this, out, "d0", instruction.op2);
                out << "\tfcvtzs x0, d0\n";
            } else if (isVariable(instruction.op2.op) && getVariable(instruction.op2.op).type == VarType::VAR_STRING)
                emit_load(*this, out, "x0", instruction.op2, true);
            else
                emit_load(*this, out, "x0", instruction.op2);
            store_assignment("x0", instruction.op1);
            break;
        }
        case ADD:
        case SUB:
        case MUL:
        case AND:
        case OR:
        case XOR: {
            const Operand &lhs = instruction.op3.op.empty() ? instruction.op1 : instruction.op2;
            const Operand &rhs = instruction.op3.op.empty() ? instruction.op2 : instruction.op3;
            const Operand &dst = instruction.op3.op.empty() ? instruction.op1 : instruction.op1;
            if (isVariable(dst.op) && getVariable(dst.op).type == VarType::VAR_FLOAT) {
                emit_float_load(*this, out, "d0", lhs);
                emit_float_load(*this, out, "d1", rhs);
                const char *op = instruction.instruction == ADD ? "fadd" : instruction.instruction == SUB ? "fsub" :
                                 instruction.instruction == MUL ? "fmul" : instruction.instruction == DIV ? "fdiv" : nullptr;
                if (op == nullptr)
                    throw mx::Exception("ARM64: bitwise operation requires an integer destination");
                out << "\t" << op << " d0, d0, d1\n";
                emit_float_store(*this, out, "d0", dst);
            } else {
                emit_load(*this, out, "x0", lhs);
                if ((instruction.instruction == ADD || instruction.instruction == SUB) &&
                    rhs.type == OperandType::OP_CONSTANT && !isVariable(rhs.op)) {
                    const auto amount = std::stoll(rhs.op, nullptr, 0);
                    if (amount >= 0 && amount <= 4095) {
                        out << (instruction.instruction == ADD ? "\tadd" : "\tsub")
                            << " x0, x0, #" << amount << "\n";
                        store_assignment("x0", dst);
                        break;
                    }
                }
                if (instruction.instruction == MUL && rhs.type == OperandType::OP_CONSTANT &&
                    !isVariable(rhs.op)) {
                    const auto bits = static_cast<uint64_t>(std::stoll(rhs.op, nullptr, 0));
                    if (std::has_single_bit(bits)) {
                        const auto shift = std::countr_zero(bits);
                        if (shift) out << "\tlsl x0, x0, #" << shift << "\n";
                        store_assignment("x0", dst);
                        break;
                    }
                }
                emit_load(*this, out, "x1", rhs);
                const char *op = instruction.instruction == ADD ? "add" : instruction.instruction == SUB ? "sub" :
                                 instruction.instruction == MUL ? "mul" : instruction.instruction == AND ? "and" :
                                 instruction.instruction == OR ? "orr" : "eor";
                out << "\t" << op << " x0, x0, x1\n";
                store_assignment("x0", dst);
            }
            break;
        }
        case NEG:
            emit_load(*this, out, "x0", instruction.op1);
            out << "\tneg x0, x0\n";
            store_assignment("x0", instruction.op1);
            break;
        case NOT:
            emit_load(*this, out, "x0", instruction.op1);
            out << "\tcmp x0, #0\n\tcset x0, eq\n";
            store_assignment("x0", instruction.op1);
            break;
        case PRINT:
        case STRING_PRINT: {
            if (use_puts(pc)) {
                emit_load(*this, out, "x0", instruction.op2);
                out << "\tbl _puts\n\tsxtw x0, w0\n";
                ++pc;
                break;
            }
            std::vector<Operand> args;
            const bool into_buffer = instruction.instruction == STRING_PRINT;
            if (!into_buffer && !instruction.op2.op.empty()) args.push_back(instruction.op2);
            if (!instruction.op3.op.empty()) args.push_back(instruction.op3);
            for (const Operand &arg : instruction.vop) if (!arg.op.empty()) args.push_back(arg);
            /** @brief Darwin ARM64 passes variadic arguments on the stack. */
            const size_t stack_bytes = (args.size() * 8 + 15) & ~size_t(15);
            if (stack_bytes != 0) {
                if (!frame.fixed) adjust_stack(out, "sub", stack_bytes);
                for (size_t i = 0; i < args.size(); ++i) {
                    if (isVariable(args[i].op) && getVariable(args[i].op).type == VarType::VAR_FLOAT) {
                        emit_float_load(*this, out, "d0", args[i]);
                        out << "\tstr d0, [sp, #" << i * 8 << "]\n";
                    } else {
                        emit_load(*this, out, "x17", args[i]);
                        out << "\tstr x17, [sp, #" << i * 8 << "]\n";
                    }
                }
            }
            if (into_buffer) {
                const auto bytes = getVariable(instruction.op1.op).var_value.buffer_size;
                emit_load(*this, out, "x0", instruction.op1, bytes != 0);
                emit_imm(out, "x1", std::to_string(bytes ? bytes : 4096));
                emit_load(*this, out, "x2", instruction.op2);
                out << "\tbl _snprintf\n\tsxtw x0, w0\n";
            } else {
                emit_load(*this, out, "x0", instruction.op1);
                out << "\tbl _printf\n\tsxtw x0, w0\n";
            }
            if (stack_bytes != 0) {
                if (!frame.fixed) adjust_stack(out, "add", stack_bytes);
            }
            break;
        }
        case DIV:
        case MOD:
            if (isVariable(instruction.op1.op) && getVariable(instruction.op1.op).type == VarType::VAR_FLOAT) {
                emit_float_load(*this, out, "d0", instruction.op3.op.empty() ? instruction.op1 : instruction.op2);
                emit_float_load(*this, out, "d1", instruction.op3.op.empty() ? instruction.op2 : instruction.op3);
                if (instruction.instruction == MOD)
                    throw mx::Exception("ARM64: floating-point modulo is not supported");
                out << "\tfdiv d0, d0, d1\n";
                emit_float_store(*this, out, "d0", instruction.op1);
            } else {
                emit_load(*this, out, "x0", instruction.op3.op.empty() ? instruction.op1 : instruction.op2);
                emit_load(*this, out, "x1", instruction.op3.op.empty() ? instruction.op2 : instruction.op3);
                if (instruction.instruction == MOD)
                    out << "\tmov x2, x0\n";
                out << "\tsdiv x0, x0, x1\n";
                if (instruction.instruction == MOD)
                    out << "\tmsub x0, x0, x1, x2\n";
                store_assignment("x0", instruction.op1);
            }
            break;
        case CMP:
            if ((isVariable(instruction.op1.op) && getVariable(instruction.op1.op).type == VarType::VAR_FLOAT) ||
                (isVariable(instruction.op2.op) && getVariable(instruction.op2.op).type == VarType::VAR_FLOAT)) {
                emit_float_load(*this, out, "d0", instruction.op1);
                emit_float_load(*this, out, "d1", instruction.op2);
                out << "\tfcmp d0, d1\n";
            } else {
                emit_load(*this, out, "x0", instruction.op1);
                if (!needs_parity && instruction.op2.type == OperandType::OP_CONSTANT &&
                    !isVariable(instruction.op2.op)) {
                    const auto immediate = std::stoll(instruction.op2.op, nullptr, 0);
                    if (immediate >= 0 && immediate <= 4095) {
                        out << "\tcmp x0, #" << immediate << "\n";
                        break;
                    }
                    if (immediate < 0 && immediate >= -4095) {
                        out << "\tcmn x0, #" << -immediate << "\n";
                        break;
                    }
                }
                emit_load(*this, out, "x1", instruction.op2);
                out << "\tcmp x0, x1\n";
                if (!needs_parity)
                    break;
                /** @brief Keep the x86 parity-flag equivalent in x19 for JP/JNP.
                 * ARM has no parity flag, so calculate parity of the low byte
                 * of the subtraction result explicitly. */
                out << "\tsub x17, x0, x1\n\tand x17, x17, #255\n"
                    << "\teor x17, x17, x17, lsr #4\n\teor x17, x17, x17, lsr #2\n"
                    << "\teor x17, x17, x17, lsr #1\n\tand x19, x17, #1\n";
            }
            break;
        case FCMP:
            emit_float_load(*this, out, "d0", instruction.op1);
            emit_float_load(*this, out, "d1", instruction.op2);
            out << "\tfcmp d0, d1\n";
            break;
        case JMP:
            out << "\tb ." << instruction.op1.op << "\n";
            break;
        case JE:
        case JZ:
            out << "\tb.eq ." << instruction.op1.op << "\n";
            break;
        case JNE:
        case JNZ:
            out << "\tb.ne ." << instruction.op1.op << "\n";
            break;
        case JL: out << "\tb.lt ." << instruction.op1.op << "\n"; break;
        case JLE: out << "\tb.le ." << instruction.op1.op << "\n"; break;
        case JG: out << "\tb.gt ." << instruction.op1.op << "\n"; break;
        case JGE: out << "\tb.ge ." << instruction.op1.op << "\n"; break;
        case JA: out << "\tb.hi ." << instruction.op1.op << "\n"; break;
        case JAE: out << "\tb.hs ." << instruction.op1.op << "\n"; break;
        case JB: out << "\tb.lo ." << instruction.op1.op << "\n"; break;
        case JBE: out << "\tb.ls ." << instruction.op1.op << "\n"; break;
        case JC: out << "\tb.cs ." << instruction.op1.op << "\n"; break;
        case JNC: out << "\tb.cc ." << instruction.op1.op << "\n"; break;
        case JO: out << "\tb.vs ." << instruction.op1.op << "\n"; break;
        case JNO: out << "\tb.vc ." << instruction.op1.op << "\n"; break;
        case JS: out << "\tb.mi ." << instruction.op1.op << "\n"; break;
        case JNS: out << "\tb.pl ." << instruction.op1.op << "\n"; break;
        case JP: out << "\tcbz x19, ." << instruction.op1.op << "\n"; break;
        case JNP: out << "\tcbnz x19, ." << instruction.op1.op << "\n"; break;
        case CALL: {
            if (!isFunctionValid(instruction.op1.op))
                throw mx::Exception("ARM64: function not found: " + instruction.op1.op);
            if (owned_slots.contains(return_slot)) release_owned(return_slot);
            const auto dest = labels.find(instruction.op1.op);
            if (dest != labels.end() && native_parameters.contains(dest->second.first)) {
                const auto &args = native_parameters.at(dest->second.first);
                for (size_t index = 0; index < args.size(); ++index)
                    emit_load(*this, out, "x" + std::to_string(index), call_input(pc, args[index]));
                out << "\tbl .arm64_native_entry_" << dest->second.first << "\n";
            } else {
                out << "\tbl " << getPlatformSymbolName(getMangledName(instruction.op1)) << "\n";
            }
            if (isVariable("rax") && !void_entries.contains(destination(pc))) {
                Operand result;
                result.op = "rax";
                if (getVariable("rax").type == VarType::VAR_FLOAT) {
                    emit_float_store(*this, out, "d0", result);
                } else {
                    store_assignment("x0", result);
                }
            }
            break;
        }
        case INVOKE: {
            const auto &name = instruction.op1.op;
            if (name.empty())
                throw mx::Exception("ARM64: invoke requires a function name");
            const auto *signature = find_native_signature(name);
            const auto variadic = variadic_prefix(name);
            std::vector<Operand> args;
            if (!instruction.op2.op.empty()) args.push_back(instruction.op2);
            if (!instruction.op3.op.empty()) args.push_back(instruction.op3);
            for (const Operand &arg : instruction.vop) if (!arg.op.empty()) args.push_back(arg);
            struct StackArgument {
                const Operand &operand;
                native::NativeParameter parameter;
                size_t offset;
            };
            std::vector<StackArgument> stack_args;
            size_t integer_register = 0;
            size_t float_register = 0;
            size_t stack_size = 0;
            for (size_t index = 0; index < args.size(); ++index) {
                const Operand &arg = call_input(pc, args[index]);
                native::NativeParameter parameter{
                    isVariable(arg.op) && getVariable(arg.op).type == VarType::VAR_FLOAT
                        ? RealType::double_precision : RealType::none, 8};
                if (signature && index < signature->parameters.size())
                    parameter = signature->parameters[index];
                const bool unnamed = variadic && index >= *variadic;
                if (unnamed) parameter.size = 8;
                const bool floating = parameter.real != RealType::none;
                if (!unnamed && floating && float_register < 8) {
                    emit_float_argument(*this, out, float_register++, arg, parameter.real);
                } else if (!unnamed && !floating && integer_register < 8) {
                    emit_integer_argument(*this, out, "x" + std::to_string(integer_register++), arg);
                } else {
                    /** @brief Darwin packs fixed stack arguments at their natural size and alignment. */
                    stack_size = (stack_size + parameter.size - 1) & ~(parameter.size - 1);
                    stack_args.push_back({arg, parameter, stack_size});
                    stack_size += parameter.size;
                }
            }
            const size_t stack_bytes = (stack_size + 15) & ~size_t(15);
            if (stack_bytes != 0) {
                if (!frame.fixed) adjust_stack(out, "sub", stack_bytes);
                for (const auto &arg : stack_args) {
                    if (arg.parameter.real != RealType::none) {
                        emit_float_argument(*this, out, 16, arg.operand, arg.parameter.real);
                        out << "\tstr " << (arg.parameter.real == RealType::single ? "s16" : "d16");
                    } else {
                        emit_integer_argument(*this, out, "x17", arg.operand);
                        if (arg.parameter.size == 1) out << "\tstrb w17";
                        else if (arg.parameter.size == 2) out << "\tstrh w17";
                        else out << "\tstr " << (arg.parameter.size == 4 ? "w17" : "x17");
                    }
                    out << ", [sp, #" << arg.offset << "]\n";
                }
            }
            if (name == "abs" && args.size() == 1 && integer_register == 1) {
                out << "\tcmp x0, #0\n\tcneg x0, x0, lt\n";
                break;
            }
            out << "\tbl " << getPlatformSymbolName(name == "abs" ? "llabs" : name) << "\n";
            emit_call_result(out, signature);
            if (variadic)
                out << "\tsxtw x0, w0\n";
            if (stack_bytes != 0) {
                if (!frame.fixed) adjust_stack(out, "add", stack_bytes);
            }
            break;
        }
        case TO_INT:
            if (!isVariable(instruction.op1.op) || getVariable(instruction.op1.op).type != VarType::VAR_INTEGER)
                throw mx::Exception("ARM64: to_int destination must be an integer variable");
            if (isVariable(instruction.op2.op) && getVariable(instruction.op2.op).type == VarType::VAR_FLOAT) {
                emit_float_load(*this, out, "d0", instruction.op2);
                out << "\tfcvtzs x0, d0\n";
            } else if (isVariable(instruction.op2.op) && getVariable(instruction.op2.op).type == VarType::VAR_STRING) {
                emit_load(*this, out, "x0", instruction.op2, true);
                out << "\tbl _atol\n";
            } else {
                emit_load(*this, out, "x0", instruction.op2);
            }
            store_assignment("x0", instruction.op1);
            break;
        case TO_FLOAT:
            if (!isVariable(instruction.op1.op) || getVariable(instruction.op1.op).type != VarType::VAR_FLOAT)
                throw mx::Exception("ARM64: to_float destination must be a float variable");
            if (isVariable(instruction.op2.op) && getVariable(instruction.op2.op).type == VarType::VAR_FLOAT) {
                emit_float_load(*this, out, "d0", instruction.op2);
            } else if (isVariable(instruction.op2.op) && getVariable(instruction.op2.op).type == VarType::VAR_STRING) {
                emit_load(*this, out, "x0", instruction.op2, true);
                out << "\tbl _atof\n";
            } else {
                if (!isVariable(instruction.op2.op)) emit_float_load(*this, out, "d0", instruction.op2);
                else {
                    emit_load(*this, out, "x0", instruction.op2);
                    out << "\tscvtf d0, x0\n";
                }
            }
            emit_float_store(*this, out, "d0", instruction.op1);
            break;
        case RETURN:
            if (!isVariable(instruction.op1.op)) throw mx::Exception("ARM64: return value must be a variable");
            if (getVariable(instruction.op1.op).type == VarType::VAR_FLOAT)
                emit_float_store(*this, out, "d0", instruction.op1);
            else if (getVariable(instruction.op1.op).type == VarType::VAR_BYTE)
                store_assignment("w0", instruction.op1);
            else
                store_assignment("x0", instruction.op1, heap_results[pc]);
            break;
        case RET:
            if (!object && frame_owner[pc] == 0 && !owned_slots.empty()) {
                out << "\tstr x0, [sp, #-16]!\n\tstr d0, [sp, #8]\n";
                release_program_slots();
                out << "\tldr d0, [sp, #8]\n\tldr x0, [sp], #16\n";
            }
            if (isVariable("rax") && !void_entries.contains(routine[pc]) && !direct_results.contains(pc)) {
                Operand result;
                result.op = "rax";
                if (getVariable("rax").type == VarType::VAR_FLOAT)
                    emit_float_load(*this, out, "d0", result);
                else
                    emit_load(*this, out, "x0", result);
            }
            emit_epilogue(out, frame);
            break;
        case DONE:
            release_program_slots();
            if (!object && uses_std_module)
                out << "\tbl _free_program_args\n";
            out << "\tmov x0, #0\n";
            done_found = true;
            emit_epilogue(out, frame);
            break;
        case EXIT:
            if (!owned_slots.empty()) {
                emit_load(*this, out, "x0", instruction.op1);
                out << "\tstr x0, [sp, #-16]!\n";
                release_program_slots();
                if (!object && uses_std_module) out << "\tbl _free_program_args\n";
                out << "\tldr x0, [sp], #16\n\tbl _exit\n";
                break;
            }
            if (!object && uses_std_module) {
                if (instruction.op1.type == OperandType::OP_CONSTANT) {
                    out << "\tbl _free_program_args\n";
                    emit_load(*this, out, "x0", instruction.op1);
                } else {
                    emit_load(*this, out, "x19", instruction.op1);
                    out << "\tbl _free_program_args\n\tmov x0, x19\n";
                }
            } else {
                emit_load(*this, out, "x0", instruction.op1);
            }
            out << "\tbl _exit\n";
            break;
        case ALLOC:
            if (static_arrays.contains(arm_symbol(*this, instruction.op1))) break;
            if (!isVariable(instruction.op1.op) || getVariable(instruction.op1.op).type != VarType::VAR_POINTER)
                throw mx::Exception("ARM64: alloc destination must be a pointer variable");
            if (!instruction.op3.op.empty()) emit_load(*this, out, "x0", instruction.op3);
            else emit_imm(out, "x0", "1");
            if (!instruction.op2.op.empty()) emit_load(*this, out, "x1", instruction.op2);
            else emit_imm(out, "x1", "8");
            out << "\tbl _calloc\n";
            store_assignment("x0", instruction.op1, true);
            break;
        case REALLOC: {
            if (!isVariable(instruction.op1.op) || getVariable(instruction.op1.op).type != VarType::VAR_POINTER)
                throw mx::Exception("ARM64: realloc destination must be a pointer variable");
            emit_load(*this, out, "x0", instruction.op1);
            const auto slot = arm_symbol(*this, instruction.op1);
            if (owned_slots.contains(slot)) {
                emit_address(out, "x16", slot + "_heap_owned");
                out << "\tldrb w17, [x16]\n\tcmp w17, #0\n\tcsel x0, xzr, x0, eq\n";
            }
            if (!instruction.op3.op.empty()) emit_load(*this, out, "x1", instruction.op3);
            else emit_imm(out, "x1", "1");
            if (!instruction.op2.op.empty()) emit_load(*this, out, "x2", instruction.op2);
            else emit_imm(out, "x2", "8");
            const auto done = ".arm64_realloc_done_" + std::to_string(pc);
            const auto zero = ".arm64_realloc_zero_" + std::to_string(pc);
            out << "\tcmp x2, #0\n\tb.le " << done << "\n";
            out << "\tcmp x1, #0\n\tb.lt " << done << "\n\tb.eq " << zero << "\n";
            out << "\tumulh x3, x1, x2\n\tcbnz x3, " << done << "\n";
            out << "\tmul x1, x1, x2\n\ttbnz x1, #63, " << done << "\n";
            out << "\tbl _realloc\n\tcbz x0, " << done << "\n";
            emit_store(*this, out, "x0", instruction.op1);
            const bool tracks_ownership = owned_slots.contains(slot) || transfer_temps.contains(slot);
            if (tracks_ownership) {
                out << "\tmov w17, #1\n";
                store_ownership(slot, "w17");
            }
            out << "\tb " << done << "\n" << zero << ":\n\tbl _free\n";
            emit_store(*this, out, "xzr", instruction.op1);
            if (tracks_ownership) store_ownership(slot, "wzr");
            out << done << ":\n";
            break;
        }
        case FREE: {
            const auto slot = arm_symbol(*this, instruction.op1);
            if (static_arrays.contains(slot)) break;
            if (owned_slots.contains(slot)) {
                release_owned(slot);
                emit_store(*this, out, "xzr", instruction.op1);
                break;
            }
            if (!isVariable(instruction.op1.op) || getVariable(instruction.op1.op).type != VarType::VAR_POINTER)
                throw mx::Exception("ARM64: free requires a pointer variable");
            emit_load(*this, out, "x0", instruction.op1);
            out << "\tcbz x0, .arm64_free_done_" << pc << "\n\tbl _free\n.arm64_free_done_" << pc << ":\n";
            store_assignment("xzr", instruction.op1);
            break;
        }
        case LOAD: {
            if (!isVariable(instruction.op1.op) || !isVariable(instruction.op2.op))
                throw mx::Exception("ARM64: load requires destination and pointer operands");
            if (static_arrays.contains(arm_symbol(*this, instruction.op2)))
                emit_address(out, "x0", arm_symbol(*this, instruction.op2));
            else
                emit_load(*this, out, "x0", instruction.op2);
            const auto address = index_address(instruction,
                getVariable(instruction.op1.op).type == VarType::VAR_BYTE ? 0 : 3);
            if (getVariable(instruction.op1.op).type == VarType::VAR_FLOAT) {
                out << "\tldr d0, " << address << "\n";
                emit_float_store(*this, out, "d0", instruction.op1);
            } else {
                if (getVariable(instruction.op1.op).type == VarType::VAR_BYTE) out << "\tldrb w2, " << address << "\n";
                else out << "\tldr x2, " << address << "\n";
                store_assignment("x2", instruction.op1);
            }
            break;
        }
        case STORE: {
            if (!isVariable(instruction.op2.op))
                throw mx::Exception("ARM64: store requires a pointer destination");
            if (static_arrays.contains(arm_symbol(*this, instruction.op2))) {
                const bool cached = pc && !entries.contains(pc) && immediate_static_store(instruction) &&
                    immediate_static_store(inc[pc - 1]) && inc[pc - 1].op2.op == instruction.op2.op;
                if (!cached) emit_address(out, "x0", arm_symbol(*this, instruction.op2));
            } else {
                emit_load(*this, out, "x0", instruction.op2);
            }
            const bool byte = isVariable(instruction.op1.op) &&
                getVariable(instruction.op1.op).type == VarType::VAR_BYTE;
            const auto address = index_address(instruction, byte ? 0 : 3);
            if (isVariable(instruction.op1.op) && getVariable(instruction.op1.op).type == VarType::VAR_FLOAT) {
                emit_float_load(*this, out, "d0", instruction.op1);
                out << "\tstr d0, " << address << "\n";
            } else if (instruction.op1.type == OperandType::OP_CONSTANT && instruction.op1.op == "0") {
                out << "\tstr xzr, " << address << "\n";
            } else {
                if (isVariable(instruction.op1.op) && getVariable(instruction.op1.op).type == VarType::VAR_STRING)
                    emit_load(*this, out, "x2", instruction.op1, true);
                else emit_load(*this, out, "x2", instruction.op1);
                if (isVariable(instruction.op1.op) && getVariable(instruction.op1.op).type == VarType::VAR_BYTE)
                    out << "\tstrb w2, " << address << "\n";
                else out << "\tstr x2, " << address << "\n";
            }
            break;
        }
        case PUSH:
            if (frame.fixed) {
                const bool floating = isVariable(instruction.op1.op) &&
                    getVariable(instruction.op1.op).type == VarType::VAR_FLOAT;
                if (floating) emit_float_load(*this, out, "d0", instruction.op1);
                else emit_load(*this, out, "x0", instruction.op1);
                out << "\tstr " << (floating ? "d0" : "x0") << ", [sp, #"
                    << frame.outgoing + stack_slot[pc] << "]\n";
                break;
            }
            if (isVariable(instruction.op1.op) && getVariable(instruction.op1.op).type == VarType::VAR_FLOAT) {
                emit_float_load(*this, out, "d0", instruction.op1);
                out << "\tstr d0, [sp, #-16]!\n";
            } else {
                emit_load(*this, out, "x0", instruction.op1, isVariable(instruction.op1.op) &&
                         getVariable(instruction.op1.op).type == VarType::VAR_STRING);
                out << "\tstr x0, [sp, #-16]!\n";
            }
            break;
        case POP:
            if (!isVariable(instruction.op1.op)) throw mx::Exception("ARM64: pop destination must be a variable");
            if (frame.fixed) {
                const bool floating = getVariable(instruction.op1.op).type == VarType::VAR_FLOAT;
                out << "\tldr " << (floating ? "d0" : "x0") << ", [sp, #"
                    << frame.outgoing + stack_slot[pc] << "]\n";
                if (floating) emit_float_store(*this, out, "d0", instruction.op1);
                else store_assignment("x0", instruction.op1);
                break;
            }
            if (getVariable(instruction.op1.op).type == VarType::VAR_FLOAT) {
                out << "\tldr d0, [sp], #16\n";
                emit_float_store(*this, out, "d0", instruction.op1);
            } else {
                out << "\tldr x0, [sp], #16\n";
                store_assignment("x0", instruction.op1);
            }
            break;
        case STACK_LOAD:
            if (!isVariable(instruction.op1.op)) throw mx::Exception("ARM64: stack_load destination must be a variable");
            emit_load(*this, out, "x0", instruction.op2);
            out << "\tlsl x0, x0, #1\n\tldr x1, [sp, x0, lsl #3]\n";
            if (getVariable(instruction.op1.op).type == VarType::VAR_FLOAT) {
                out << "\tfmov d0, x1\n";
                emit_float_store(*this, out, "d0", instruction.op1);
            } else store_assignment("x1", instruction.op1);
            break;
        case STACK_STORE:
            if (!isVariable(instruction.op1.op)) throw mx::Exception("ARM64: stack_store source must be a variable");
            emit_load(*this, out, "x0", instruction.op2);
            out << "\tlsl x0, x0, #1\n";
            if (getVariable(instruction.op1.op).type == VarType::VAR_FLOAT) {
                emit_float_load(*this, out, "d0", instruction.op1);
                out << "\tstr d0, [sp, x0, lsl #3]\n";
            } else {
                emit_load(*this, out, "x1", instruction.op1, getVariable(instruction.op1.op).type == VarType::VAR_STRING);
                out << "\tstr x1, [sp, x0, lsl #3]\n";
            }
            break;
        case STACK_SUB:
            if (!instruction.op1.op.empty()) emit_load(*this, out, "x0", instruction.op1);
            else emit_imm(out, "x0", "1");
            out << "\tlsl x0, x0, #4\n\tadd sp, sp, x0\n";
            break;
        case GETLINE: {
            if (!isVariable(instruction.op1.op) || getVariable(instruction.op1.op).type != VarType::VAR_STRING ||
                getVariable(instruction.op1.op).var_value.buffer_size == 0)
                throw mx::Exception("ARM64: getline destination must be a string buffer variable");
            const std::string skip = ".arm64_getline_done_" + std::to_string(pc);
            emit_load(*this, out, "x0", instruction.op1, true);
            emit_imm(out, "x1", std::to_string(getVariable(instruction.op1.op).var_value.buffer_size));
            out << "\tadrp x16, ___stdinp@GOTPAGE\n\tldr x16, [x16, ___stdinp@GOTPAGEOFF]\n";
            out << "\tldr x2, [x16]\n\tbl _fgets\n\tcbz x0, " << skip << "\n";
            out << "\tbl _strlen\n\tcbz x0, " << skip << "\n\tsub x2, x0, #1\n";
            emit_load(*this, out, "x1", instruction.op1, true);
            out << "\tldrb w3, [x1, x2]\n\tcmp w3, #10\n\tb.ne " << skip
                << "\n\tstrb wzr, [x1, x2]\n" << skip << ":\n";
            break;
        }
        case LEA:
            emit_load(*this, out, "x0", instruction.op2, true);
            store_assignment("x0", instruction.op1);
            break;
        default:
            throw mx::Exception("ARM64: unsupported instruction " + std::to_string(static_cast<unsigned>(instruction.instruction)) +
                                "; use --target macos for the existing x86-64 backend");
        }
    }

    if (!object && !done_found)
        throw mx::Exception("Program missing done to signal completion.");
    if (needs_bounds_trap) {
        out << ".arm64_bounds_trap:\n";
        release_program_slots();
        if (!object && uses_std_module) out << "\tbl _free_program_args\n";
        out << "\tmov w0, #1\n\tbl _exit\n\tbrk #0\n";
    }
    std::ostringstream allocated;
    allocate_local_registers(allocated, lower_frame_registers(out.str(), registers), aligned, reserved);
    std::unordered_set<std::string> procedures;
    for (const auto &[label, location] : labels)
        if (location.second && void_entries.contains(location.first))
            procedures.insert(getPlatformSymbolName(name + "_" + label));
    finish_arm64(output, allocated.str(), private_slots && !cross_frame, name, std::move(local_slots), procedures, reserved);
    std::cout << Col("MXVM: Compiled: ", mx::Color::BRIGHT_BLUE) << name << ".s"
              << Col(" platform: ", mx::Color::BRIGHT_CYAN) << "macOS ARM64\n";
}

}
