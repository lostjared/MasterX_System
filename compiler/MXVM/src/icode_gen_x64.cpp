/**
 * @file icode_gen_x64.cpp
 * @brief x86-64 Win64 ABI native code generator for Windows
 * @author Jared Bruni
 */
#include "mxvm/icode.hpp"
#include "mxvk_native_signature.hpp"
#include "native_registers.hpp"
#include "native_string_print.hpp"
#include "native_math.hpp"

#include <algorithm>
#include <bit>
#include <cctype>
#include <charconv>
#include <cmath>
#include <limits>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <set>
#include <sstream>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace mxvm {

    extern size_t xmm_offset;
    static int error_label_count = 0;

    using native::RealType;

    std::string Program::x64_getRegisterByIndex(int index, VarType type) {
        if (type == VarType::VAR_FLOAT) {
            if (index < 4)
                return "%xmm" + std::to_string(index);
            return "[stack]";
        }
        static const char *ireg[] = {"%rcx", "%rdx", "%r8", "%r9"};
        if (index < 4)
            return ireg[index];
        return "[stack]";
    }

    static inline bool is_stdio_name(const std::string &s) {
        return s == "stdin" || s == "stdout" || s == "stderr";
    }
    static inline int stdio_index(const std::string &s) {
        return s == "stdin" ? 0 : (s == "stdout" ? 1 : 2);
    }

    static bool x64_integer_literal(const Operand &op, int64_t &value);

    static std::string x64_register32(const std::string &reg) {
        return reg[2] >= '0' && reg[2] <= '9' ? reg + "d" : "%e" + reg.substr(2);
    }

    static void x64_loadIntegerImmediate(std::ostream &out, const Operand &op, const std::string &reg) {
        int64_t value;
        if (x64_integer_literal(op, value) && value >= 0 && value <= UINT32_MAX) {
            out << "\tmovl $" << value << ", " << x64_register32(reg) << "\n";
        } else {
            out << "\tmovq $" << op.op << ", " << reg << "\n";
        }
    }

    static bool x64_real_literal(const Operand &op) {
        return op.type == OperandType::OP_CONSTANT && op.op.find_first_of(".eE") != std::string::npos &&
               op.op.find_first_of("xX") == std::string::npos;
    }

    void Program::x64_analyzeRegAlloc(size_t first, size_t end, bool leaf) {
        x64_reg_vars.clear();
        x64_reg_save_order.clear();

        std::vector<std::string> available_regs;
        if (leaf)
            available_regs = {"%r10", "%r11", "%r9", "%r8"};

        if (leaf && first < inc.size()) {
            for (const auto &[label, location] : labels) {
                if (location.second && location.first == first) {
                    auto entry = x64_parameters.find(name + "_" + label);
                    if (entry != x64_parameters.end() && entry->second.size() >= 3) {
                        available_regs.pop_back();
                        if (entry->second.size() >= 4)
                            available_regs.pop_back();
                    }
                    break;
                }
            }
        }

        const size_t volatile_count = available_regs.size();
        available_regs.insert(available_regs.end(), {"%rbx", "%r14", "%r15", "%rsi", "%rdi", "%r12", "%r13"});
        const auto weights = native::register_weights(*this, first, end);
        std::unordered_map<std::string, size_t> usage_count;
        auto countOp = [&](const Operand &op, size_t weight) {
            if (!op.op.empty() && isVariable(op.op)) {
                Variable &v = getVariable(op.op);
                if (v.type == VarType::VAR_INTEGER && !v.is_global && op.op != "rax" && !is_stdio_name(op.op) &&
                    !x64_uncached.contains(getMangledName(op))) {
                    usage_count[op.op] += weight;
                }
            }
        };

        for (size_t index = first; index < end; ++index) {
            const auto &instr = inc[index];
            const auto weight = weights[index - first];
            countOp(instr.op1, weight);
            countOp(instr.op2, weight);
            countOp(instr.op3, weight);
            for (const auto &vop : instr.vop)
                countOp(vop, weight);
        }

        std::vector<std::pair<std::string, size_t>> sorted_vars(usage_count.begin(), usage_count.end());
        // Keep allocation stable when variables have equal frequency.  This
        // makes generated assembly reproducible and prevents harmless hash
        // iteration order changes from moving variables between registers.
        std::sort(sorted_vars.begin(), sorted_vars.end(),
                  [](const auto &a, const auto &b) {
                      if (a.second != b.second)
                          return a.second > b.second;
                      return a.first < b.first;
                  });

        size_t n = std::min(available_regs.size(), sorted_vars.size());
        for (size_t i = 0; i < n; ++i) {
            // Only extend a leaf frame when the saved traffic justifies
            // the push, unwind record and pop for a nonvolatile register.
            if (sorted_vars[i].second >= (leaf && i >= volatile_count ? 6u : 2u)) {
                x64_reg_vars[sorted_vars[i].first] = available_regs[i];
                if (i >= volatile_count)
                    x64_reg_save_order.push_back(available_regs[i]);
            }
        }
    }

    void Program::x64_emitFlushRegs(std::ostream &out, const std::unordered_set<std::string> *access) {
        for (const auto &[var, reg] : x64_reg_vars) {
            if (x64_locals.contains(var) || (access && !access->contains(getMangledName(var))))
                continue;
            out << "\tmovq " << reg << ", " << getMangledName(var) << "(%rip)\n";
        }
    }

    void Program::x64_emitReloadRegs(std::ostream &out, bool initial_load,
                                    const std::unordered_set<std::string> *access,
                                    const std::unordered_set<std::string> &restored) {
        for (const auto &[var, reg] : x64_reg_vars) {
            if (x64_locals.contains(var) || restored.contains(getMangledName(var)) ||
                (access && !access->contains(getMangledName(var))))
                continue;
            if (initial_load) {
                if (isVariable(var)) {
                    const auto &initial = getVariable(var);
                    if (initial.type == VarType::VAR_INTEGER) {
                        out << "\tmovq $" << initial.var_value.int_value << ", " << reg << "\n";
                        continue;
                    }
                }
            }
            out << "\tmovq " << getMangledName(var) << "(%rip), " << reg << "\n";
        }
    }

    void Program::x64_emitSaveRegs(std::ostream &out) {
        for (const auto &reg : x64_reg_save_order) {
            out << "\tpushq " << reg << "\n";
            out << "\t.seh_pushreg " << reg << "\n";
        }
    }

    void Program::x64_emitRestoreRegs(std::ostream &out) {
        if (x64_dynamic_stack)
            out << "\tleaq " << x64_call_area_size << "(%rbp), %rsp\n";
        else if (x64_call_area_size)
            out << "\taddq $" << x64_call_area_size << ", %rsp\n";
        for (auto it = x64_reg_save_order.rbegin(); it != x64_reg_save_order.rend(); ++it)
            out << "\tpopq " << *it << "\n";
        if (x64_dynamic_stack)
            out << "\tpopq %rbp\n";
    }

    std::string Program::x64_memory(const Operand &op) {
        auto it = x64_locals.find(op.op);
        if (it != x64_locals.end() && !it->second.empty())
            return it->second;
        return getMangledName(op) + "(%rip)";
    }

    void Program::x64_emitStoreVar(std::ostream &out, const std::string &srcReg, const Operand &dest) {
        auto it = x64_reg_vars.find(dest.op);
        if (it != x64_reg_vars.end()) {
            if (srcReg != it->second)
                out << "\tmovq " << srcReg << ", " << it->second << "\n";
        } else {
            out << "\tmovq " << srcReg << ", " << x64_memory(dest) << "\n";
        }
    }

    void Program::x64_emitStoreVarImm(std::ostream &out, const std::string &imm, const Operand &dest) {
        auto it = x64_reg_vars.find(dest.op);
        if (it != x64_reg_vars.end()) {
            out << "\tmovq $" << imm << ", " << it->second << "\n";
        } else {
            int64_t value;
            const char *end = imm.data() + imm.size();
            auto parsed = std::from_chars(imm.data(), end, value);
            if (parsed.ptr == end && parsed.ec == std::errc{} && value >= INT32_MIN && value <= INT32_MAX)
                out << "\tmovq $" << imm << ", " << x64_memory(dest) << "\n";
            else
                out << "\tmovabsq $" << imm << ", %rax\n\tmovq %rax, " << x64_memory(dest) << "\n";
        }
    }

    void Program::x64_emitLoadVar(std::ostream &out, const std::string &dstReg, const Operand &src) {
        auto it = x64_reg_vars.find(src.op);
        if (it != x64_reg_vars.end()) {
            if (dstReg != it->second)
                out << "\tmovq " << it->second << ", " << dstReg << "\n";
        } else {
            out << "\tmovq " << x64_memory(src) << ", " << dstReg << "\n";
        }
    }

    static void x64_allocate_frame(std::ostream &out, size_t bytes) {
        if (bytes >= 4096) {
            out << "\tmovq $-4096, %r10\n1:\n\ttestb $0, (%rsp,%r10)\n";
            out << "\tsubq $4096, %r10\n\tcmpq $-" << bytes << ", %r10\n\tjge 1b\n";
        }
        out << "\tsubq $" << bytes << ", %rsp\n";
    }

    size_t Program::x64_reserve_call_area(std::ostream &out, size_t spill_bytes) {
        if (x64_call_area_reserved)
            return 0;
        const size_t area = 32 + spill_bytes;
        out << "\tmovq %rsp, %r11\n\tandq $-16, %rsp\n";
        x64_allocate_frame(out, (area + 23) & ~size_t(15));
        out << "\tmovq %r11, " << area << "(%rsp)\n";
        return area;
    }

    void Program::x64_release_call_area(std::ostream &out, size_t total) {
        if (total)
            out << "\tmovq " << total << "(%rsp), %rsp\n";
    }
    void Program::x64_emit_iob_func(std::ostream &out, int index, const std::string &dstReg) {
        out << "\tmov $" << index << ", %ecx\n";
        size_t total = x64_reserve_call_area(out, 0);
        out << "\tcall __acrt_iob_func\n";
        x64_release_call_area(out, total);
        if (dstReg != "%rax")
            out << "\tmov %rax, " << dstReg << "\n";
    }

    std::string Program::x64_floatLiteral(const Operand &op) {
        auto bits = std::bit_cast<uint64_t>(std::stod(op.op));
        auto entry = x64_float_pool.emplace(bits, x64_float_pool.size());
        return ".Lmx_real_" + std::to_string(entry.first->second);
    }

    int Program::x64_generateLoadVar(std::ostream &out, VarType type, std::string reg, const Operand &op) {
        int count = 0;
        if (isVariable(op.op)) {
            Variable &v = getVariable(op.op);

            if ((v.type == VarType::VAR_EXTERN || v.type == VarType::VAR_POINTER) && is_stdio_name(op.op)) {
                x64_emit_iob_func(out, stdio_index(op.op), reg);
                return 0;
            }

            if (type == VarType::VAR_FLOAT) {
                if (v.type == VarType::VAR_FLOAT) {
                    out << "\tmovsd " << x64_memory(op) << ", " << reg << "\n";
                } else if (v.type == VarType::VAR_INTEGER || v.type == VarType::VAR_POINTER ||
                           v.type == VarType::VAR_EXTERN) {
                    auto ra = x64_reg_vars.find(op.op);
                    if (ra != x64_reg_vars.end())
                        out << "\tmovq " << ra->second << ", %rax\n";
                    else
                        out << "\tmovq " << x64_memory(op) << ", %rax\n";
                    out << "\tcvtsi2sd %rax, " << reg << "\n";
                } else if (v.type == VarType::VAR_BYTE) {
                    out << "\tmovzbq " << x64_memory(op) << ", %rax\n";
                    out << "\tcvtsi2sd %rax, " << reg << "\n";
                } else {
                    throw mx::Exception("LoadVar: unsupported source type for float");
                }
                count = 1;
            } else if (type == VarType::VAR_INTEGER || type == VarType::VAR_BYTE || type == VarType::VAR_POINTER ||
                       type == VarType::VAR_EXTERN) {
                if (v.type == VarType::VAR_FLOAT) {
                    out << "\tmovsd " << x64_memory(op) << ", %xmm4\n";
                    out << "\tcvttsd2si %xmm4, " << reg << "\n";
                } else if (v.type == VarType::VAR_INTEGER || v.type == VarType::VAR_POINTER ||
                           v.type == VarType::VAR_EXTERN) {
                    auto ra = x64_reg_vars.find(op.op);
                    if (ra != x64_reg_vars.end()) {
                        if (ra->second != reg)
                            out << "\tmovq " << ra->second << ", " << reg << "\n";
                    } else {
                        out << "\tmovq " << x64_memory(op) << ", " << reg << "\n";
                    }
                } else if (v.type == VarType::VAR_BYTE) {
                    out << "\tmovzbq " << x64_memory(op) << ", " << reg << "\n";
                } else {
                    throw mx::Exception("LoadVar: unsupported source type for integer");
                }
            } else if (type == VarType::VAR_STRING) {
                out << "\tleaq " << x64_memory(op) << ", " << reg << "\n";
            }
        } else {
            if (op.type == OperandType::OP_CONSTANT && type == VarType::VAR_INTEGER) {
                if (x64_real_literal(op))
                    out << "\tcvttsd2siq " << x64_floatLiteral(op) << "(%rip), " << reg << "\n";
                else
                    x64_loadIntegerImmediate(out, op, reg);
            } else if (op.type == OperandType::OP_CONSTANT && type == VarType::VAR_FLOAT) {
                out << "\tmovsd " << x64_floatLiteral(op) << "(%rip), " << reg << "\n";
            }
        }
        return count;
    }

    int Program::x64_generateLoadVar(std::ostream &out, int r, const Operand &op) {
        int count = 0;
        if (isVariable(op.op)) {
            Variable &v = getVariable(op.op);
            std::string reg = x64_getRegisterByIndex(r, v.type);

            if ((v.type == VarType::VAR_EXTERN || v.type == VarType::VAR_POINTER) && is_stdio_name(op.op)) {
                x64_emit_iob_func(out, stdio_index(op.op), reg);
                return 0;
            }

            switch (v.type) {
            case VarType::VAR_INTEGER:
            case VarType::VAR_POINTER:
            case VarType::VAR_EXTERN: {
                auto ra = x64_reg_vars.find(op.op);
                if (ra != x64_reg_vars.end()) {
                    if (ra->second != reg)
                        out << "\tmovq " << ra->second << ", " << reg << "\n";
                } else {
                    out << "\tmovq " << x64_memory(op) << ", " << reg << "\n";
                }
                break;
            }
            case VarType::VAR_FLOAT:
                out << "\tmovsd " << x64_memory(op) << ", " << reg << "\n";
                count = 1;
                break;
            case VarType::VAR_STRING:
                out << "\tleaq " << x64_memory(op) << ", " << reg << "\n";
                break;
            case VarType::VAR_BYTE:
                out << "\tmovzbq " << x64_memory(op) << ", " << reg << "\n";
                break;
            default:
                break;
            }
        } else {
            if (op.type == OperandType::OP_CONSTANT)
                out << "\tmovq $" << op.op << ", " << x64_getRegisterByIndex(r, VarType::VAR_INTEGER) << "\n";
        }
        return count;
    }

    bool isFunctionReturningOwnedPtr(const std::string &funcName) {
        static const std::unordered_set<std::string> funcs = {
            "inttostr",
            "realtostr",
            "floattostr",
        };
        return funcs.count(funcName) > 0;
    }

    void Program::x64_generateFunctionCall(std::ostream &out,
                                           const std::string &name,
                                           std::vector<Operand> &args, bool extend_result) {
        xmm_offset = 0;
        if ((name == "abs" || name == "llabs") && args.size() == 1 &&
            (isVariable(args[0].op) ? getVariable(args[0].op).type == VarType::VAR_INTEGER
                                    : !x64_real_literal(args[0]))) {
            x64_generateLoadVar(out, VarType::VAR_INTEGER, "%rax", args[0]);
            out << "\tcqto\n\txorq %rdx, %rax\n\tsubq %rdx, %rax\n";
            return;
        }
        const bool variadic = name == "printf" || name == "fprintf" || name == "snprintf" || name == "sprintf";
        const auto *mxvk = native::find_mxvk_signature(name);
        const bool double_parameters = native::c_math_functions.contains(name) || name == "float_to_int" ||
                                       name == "floattostr";
        const size_t stack_args = (args.size() > 4) ? (args.size() - 4) : 0;
        const size_t spill_bytes = stack_args * 8;
        auto stream_arg = [&](const Operand &op) {
            if (!is_stdio_name(op.op) || !isVariable(op.op))
                return false;
            auto type = getVariable(op.op).type;
            return type == VarType::VAR_POINTER || type == VarType::VAR_EXTERN;
        };
        const size_t streams = std::count_if(args.begin(), args.end(), stream_arg);
        size_t frame = x64_reserve_call_area(out, spill_bytes + streams * 8);
        size_t stream_offset = 32 + spill_bytes;
        for (const auto &arg : args) {
            if (stream_arg(arg)) {
                x64_emit_iob_func(out, stdio_index(arg.op), "%rax");
                out << "\tmovq %rax, " << stream_offset << "(%rsp)\n";
                stream_offset += 8;
            }
        }
        stream_offset = 32 + spill_bytes;

        static const char *GPR[4] = {"%rcx", "%rdx", "%r8", "%r9"};

        for (size_t i = 0; i < args.size(); ++i) {
            if (stream_arg(args[i])) {
                const char *dst = i < 4 ? GPR[i] : "%rax";
                out << "\tmovq " << stream_offset << "(%rsp), " << dst << "\n";
                if (i >= 4)
                    out << "\tmovq %rax, " << 8 * i << "(%rsp)\n";
                stream_offset += 8;
                continue;
            }
            VarType t = VarType::VAR_INTEGER;
            if (isVariable(args[i].op))
                t = getVariable(args[i].op).type;
            else if (x64_real_literal(args[i]))
                t = VarType::VAR_FLOAT;

            RealType parameter = (double_parameters || t == VarType::VAR_FLOAT) ? RealType::double_precision : RealType::none;
            if (mxvk && i < mxvk->parameters.size())
                parameter = mxvk->parameters[i].real;
            const bool real_argument = parameter != RealType::none;
            const bool narrow_float = parameter == RealType::single;
            if (!real_argument && (t == VarType::VAR_FLOAT || t == VarType::VAR_BYTE))
                t = VarType::VAR_INTEGER;
            if (i < 4) {
                if (real_argument) {
                    std::string xr = "%xmm" + std::to_string(i);
                    x64_generateLoadVar(out, VarType::VAR_FLOAT, xr, args[i]);
                    if (narrow_float)
                        out << "\tcvtsd2ss " << xr << ", " << xr << "\n";
                    // Windows x64 variadic calls pass floating-point values
                    // in both the XMM register and the corresponding integer
                    // register.  printf relies on the duplicated value when
                    // decoding its varargs list.
                    if (variadic)
                        out << "\tmovq " << xr << ", " << GPR[i] << "\n";
                } else {
                    int64_t immediate;
                    if (x64_integer_literal(args[i], immediate) && immediate == 0) {
                        static const char *GPR32[4] = {"%ecx", "%edx", "%r8d", "%r9d"};
                        out << "\txorl " << GPR32[i] << ", " << GPR32[i] << "\n";
                    } else {
                        x64_generateLoadVar(out, t, GPR[i], args[i]);
                    }
                }
            } else {
                const size_t off = 32 + 8 * (i - 4);
                if (real_argument) {
                    // XMM5 is volatile on Win64 and does not carry a register argument.
                    x64_generateLoadVar(out, VarType::VAR_FLOAT, "%xmm5", args[i]);
                    if (narrow_float)
                        out << "\tcvtsd2ss %xmm5, %xmm5\n";
                    out << "\tmov" << (narrow_float ? "ss" : "sd")
                        << " %xmm5, " << off << "(%rsp)\n";
                } else {
                    x64_generateLoadVar(out, t, "%rax", args[i]);
                    out << "\tmovq %rax, " << off << "(%rsp)\n";
                }
            }
        }

        out << "\tcall " << (name == "abs" ? "llabs" : name) << "\n";
        if (mxvk && mxvk->float_result)
            out << "\tcvtss2sd %xmm0, %xmm0\n";
        // Win64 returns signed int in EAX; MXVM stores it in a 64-bit slot.
        if (extend_result && mxvk && mxvk->int_result)
            out << "\tmovslq %eax, %rax\n";
        if (name != "exit")
            x64_release_call_area(out, frame);
    }

    void Program::x64_generateInvokeCall(std::ostream &out, std::vector<Operand> &op, bool extend_result) {
        if (op.empty() || op[0].op.empty())
            throw mx::Exception("invoke requires instruction name");
        std::string n = op[0].op;
        std::vector<Operand> a;
        for (size_t i = 1; i < op.size(); ++i)
            if (!op[i].op.empty())
                a.push_back(op[i]);

        if (isFunctionReturningOwnedPtr(n)) {
            this->last_call_returns_owned_ptr = true;
        } else {
            this->last_call_returns_owned_ptr = false;
        }

        x64_generateFunctionCall(out, n, a, extend_result);
    }

    static bool x64_integer_literal(const Operand &op, int64_t &value) {
        if (op.type != OperandType::OP_CONSTANT || op.op.empty())
            return false;
        const char *end = op.op.data() + op.op.size();
        auto result = std::from_chars(op.op.data(), end, value);
        return result.ec == std::errc{} && result.ptr == end;
    }

    size_t Program::x64_matchBounds(size_t n, size_t end, const std::vector<std::vector<std::string>> &targets) {
        if (n + 5 >= end || inc[n].instruction != CMP || inc[n].op2.op != "0" ||
            inc[n + 1].instruction != JL || inc[n + 2].instruction != CMP ||
            inc[n + 3].instruction != JLE || inc[n + 4].instruction != EXIT || inc[n + 4].op1.op != "1")
            return 0;
        const auto &index = inc[n].op1;
        int64_t limit;
        if (!isVariable(index.op) || getVariable(index.op).type != VarType::VAR_INTEGER ||
            getMangledName(index) != getMangledName(inc[n + 2].op1) ||
            !x64_integer_literal(inc[n + 2].op2, limit) || limit < 0 || limit > INT32_MAX)
            return 0;
        if (!targets[n + 1].empty() || !targets[n + 2].empty() || !targets[n + 3].empty() ||
            !labels.contains(inc[n + 1].op1.op) || labels.at(inc[n + 1].op1.op).first != n + 4 ||
            !labels.contains(inc[n + 3].op1.op) || labels.at(inc[n + 3].op1.op).first != n + 5)
            return 0;
        if (targets[n + 4].size() != 1 || x64_branch_uses.at(inc[n + 1].op1.op) != 1)
            return 0;
        return 5;
    }

    size_t Program::x64_pairedDivision(size_t n, size_t end, const std::vector<std::vector<std::string>> &targets) {
        const auto &first = inc[n];
        if (first.instruction != MOV || !isVariable(first.op2.op) || n + 1 >= end ||
            getVariable(first.op2.op).type != VarType::VAR_INTEGER ||
            getVariable(first.op1.op).type != VarType::VAR_INTEGER ||
            getMangledName(first.op1) == getMangledName(first.op2))
            return end;
        const auto &division = inc[n + 1];
        int64_t divisor;
        if ((division.instruction != DIV && division.instruction != MOD) || !targets[n + 1].empty() ||
            !division.op3.op.empty() || getMangledName(division.op1) != getMangledName(first.op1) ||
            !x64_integer_literal(division.op2, divisor) || divisor <= 1 ||
            std::has_single_bit(static_cast<uint64_t>(divisor)))
            return end;
        const std::string source = getMangledName(first.op2);
        for (size_t k = n + 2; k + 1 < end && targets[k].empty(); ++k) {
            const auto &i = inc[k];
            if (i.instruction != MOV && i.instruction != MUL && i.instruction != SUB && i.instruction != ADD)
                break;
            if (getMangledName(i.op1) == source || getVariable(i.op1.op).type != VarType::VAR_INTEGER ||
                is_stdio_name(i.op2.op) || is_stdio_name(i.op3.op))
                break;
            const auto &other = inc[k + 1];
            if (i.instruction == MOV && getMangledName(i.op2) == source && targets[k + 1].empty() &&
                other.instruction == (division.instruction == DIV ? MOD : DIV) && other.op3.op.empty() &&
                getMangledName(other.op1) == getMangledName(i.op1) && other.op2.op == division.op2.op)
                return k + 1;
        }
        return end;
    }

    static bool x64_constantBranch(Inc branch, int64_t lhs, int64_t rhs, bool &taken) {
        switch (branch) {
        case JE: case JZ: taken = lhs == rhs; break;
        case JNE: case JNZ: taken = lhs != rhs; break;
        case JL: taken = lhs < rhs; break;
        case JLE: taken = lhs <= rhs; break;
        case JG: taken = lhs > rhs; break;
        case JGE: taken = lhs >= rhs; break;
        case JA: taken = uint64_t(lhs) > uint64_t(rhs); break;
        case JB: taken = uint64_t(lhs) < uint64_t(rhs); break;
        default: return false;
        }
        return true;
    }

    static const char *x64_condition(Inc branch, bool invert = false) {
        switch (branch) {
        case JE: case JZ: return invert ? "ne" : "e";
        case JNE: case JNZ: return invert ? "e" : "ne";
        case JL: return invert ? "ge" : "l";
        case JLE: return invert ? "g" : "le";
        case JG: return invert ? "le" : "g";
        case JGE: return invert ? "l" : "ge";
        case JA: return invert ? "be" : "a";
        case JB: return invert ? "ae" : "b";
        default: return nullptr;
        }
    }

    bool Program::x64_privateValue(const Operand &op) {
        return !object && op.op != "rax" && isVariable(op.op) &&
               !getVariable(op.op).is_global && !is_stdio_name(op.op) &&
               getMangledName(op) == getMangledName(op.op) &&
               op.op.find('.') == std::string::npos && !x64_uncached.contains(getMangledName(op));
    }

    bool Program::x64_isolatedCall(const Instruction &i) {
        if (!x64_isolated_foreign_calls || i.instruction != CALL)
            return false;
        auto dot = i.op1.op.find('.');
        return dot != std::string::npos && x64_foreign_units.contains(i.op1.op.substr(0, dot));
    }

    bool Program::x64_restoredByCallers(const std::string &value, size_t entry) {
        if (!x64_isolated_foreign_calls || entry == 0)
            return false;
        const auto function = std::find_if(labels.begin(), labels.end(), [&](const auto &item) {
            return item.second.second && item.second.first == entry;
        });
        if (function == labels.end())
            return false;
        const auto native_name = name + "_" + function->first;
        bool called = false;
        for (size_t n = 0; n < inc.size(); ++n) {
            if (inc[n].instruction == INVOKE && (inc[n].op1.op == native_name ||
                inc[n].op1.op == native_name + "$native"))
                return false;
            if (inc[n].instruction != CALL)
                continue;
            const auto &operand = inc[n].op1;
            auto target = labels.find(operand.object == name ? operand.label : operand.op);
            if (target == labels.end() || !target->second.second || target->second.first != entry)
                continue;
            called = true;
            size_t k = n + 1;
            while (k < inc.size() && inc[k].instruction == POP && getMangledName(inc[k].op1) != value)
                ++k;
            if (k == inc.size() || inc[k].instruction != POP)
                return false;
        }
        return called;
    }

    /**
     * @brief Check every path for a read before the next definition.
     * An empty value checks whether a branch can still use the comparison flags.
     */
    bool Program::x64_deadAfter(const std::string &value, size_t next, size_t first, size_t end,
                                const std::unordered_set<size_t> &ignored,
                                const std::unordered_set<std::string> *fresh_rax, bool inputs_only) {
        const bool flags = value.empty();
        auto owner = x64_var_owner.find(value);
        const bool private_entry = owner != x64_var_owner.end() && owner->second == first;
        const bool stack_local = std::any_of(x64_locals.begin(), x64_locals.end(),
            [&](const auto &entry) { return getMangledName(entry.first) == value; });
        std::vector<size_t> pending{next};
        std::unordered_set<size_t> visited;
        while (!pending.empty()) {
            size_t n = pending.back();
            pending.pop_back();
            for (; n >= first && n < end && visited.insert(n).second; ++n) {
                if (ignored.contains(n))
                    continue;
                const auto &i = inc[n];
                const bool branch = (i.instruction >= JMP && i.instruction <= JB) ||
                                    (i.instruction >= JAE && i.instruction <= JNS);
                if (branch) {
                    if (flags && i.instruction != JMP)
                        return false;
                    size_t target = labels.at(i.op1.op).first;
                    if (target < first || target >= end)
                        return false;
                    pending.push_back(target);
                    if (i.instruction == JMP)
                        break;
                    continue;
                }
                if (i.instruction == RET) {
                    if (fresh_rax)
                        return false;
                    if (!flags && !inputs_only && !private_entry && !stack_local && !x64_restoredByCallers(value, first))
                        return false;
                    break;
                }
                if (i.instruction == EXIT || i.instruction == DONE) {
                    if ((!flags && getMangledName(i.op1) == value) || (fresh_rax && i.instruction == DONE))
                        return false;
                    break;
                }
                if (flags) {
                    if (i.instruction == CMP || i.instruction == FCMP)
                        break;
                    if (i.instruction == CALL)
                        return false;
                    continue;
                }
                if (fresh_rax && i.instruction == CALL) {
                    if (!fresh_rax->contains(getMangledName(i.op1)) ||
                        (i.op1.op.find('.') != std::string::npos && !x64_isolatedCall(i)))
                        return false;
                    break;
                }
                if (fresh_rax && i.instruction == RETURN &&
                    (n == first || inc[n - 1].instruction != INVOKE ||
                     std::any_of(labels.begin(), labels.end(), [&](const auto &label) { return label.second.first == n; })))
                    return false;
                if (i.instruction == CALL && !x64_isolatedCall(i) && !stack_local) {
                    const auto target = getMangledName(i.op1);
                    const auto access = x64_call_access.find(target);
                    const auto inputs = x64_unused_call_inputs.find(target);
                    if (access == x64_call_access.end() || (access->second.contains(value) &&
                        (inputs == x64_unused_call_inputs.end() || !inputs->second.contains(value))))
                        return false;
                }
                auto matches = [&](const Operand &op) { return getMangledName(op) == value; };
                if (matches(i.op2) || matches(i.op3) || std::any_of(i.vop.begin(), i.vop.end(), matches))
                    return false;
                if (!matches(i.op1))
                    continue;
                switch (i.instruction) {
                case MOV: case RETURN: case POP: case LOAD: case LEA:
                case TO_INT: case TO_FLOAT: case STACK_LOAD: case ALLOC:
                    break;
                case ADD: case SUB: case MUL: case DIV: case MOD: case OR: case AND: case XOR:
                    if (i.op3.op.empty())
                        return false;
                    break;
                default:
                    return false;
                }
                break;
            }
            if (fresh_rax && n == end)
                return false;
        }
        return true;
    }

    void Program::x64_analyzeRax() {
        x64_fresh_rax.clear();
        if (!x64_isolated_foreign_calls)
            return;
        std::vector<Program *> units{this};
        for (size_t n = 0; n < units.size(); ++n)
            for (const auto &child : units[n]->objects)
                if (child)
                    units.push_back(child.get());
        const std::unordered_set<size_t> ignored;
        bool changed;
        do {
            changed = false;
            for (auto *unit : units) {
                const auto rax = unit->getMangledName("rax");
                if (!unit->isVariable("rax") || unit->getVariable("rax").type != VarType::VAR_INTEGER ||
                    unit->getVariable("rax").is_global ||
                    std::any_of(unit->inc.begin(), unit->inc.end(), [&](const Instruction &i) {
                        return i.instruction == LEA && unit->getMangledName(i.op2) == rax;
                    }))
                    continue;
                std::map<size_t, std::string> entries;
                for (const auto &[label, location] : unit->labels)
                    if (location.second)
                        entries.emplace(location.first, unit->name + "_" + label);
                for (auto it = entries.begin(); it != entries.end(); ++it) {
                    const auto following = std::next(it);
                    const auto end = following == entries.end() ? unit->inc.size() : following->first;
                    if (!x64_fresh_rax.contains(it->second) &&
                        unit->x64_deadAfter(rax, it->first, it->first, end, ignored, &x64_fresh_rax)) {
                        x64_fresh_rax.insert(it->second);
                        changed = true;
                    }
                }
            }
        } while (changed);
    }

    std::unordered_set<size_t> Program::x64_planFrame(size_t first, size_t end, bool main_entry, bool uses_std,
                                                      const std::vector<std::vector<std::string>> &targets) {
        size_t outgoing = main_entry && uses_std ? 32 : 0;
        size_t depth = 0, high_water = 0;
        bool simple_leaf = true;
        x64_dynamic_stack = false;
        for (size_t n = first; n < end; ++n) {
            const auto &i = inc[n];
            if (depth && (!targets[n].empty() || (i.instruction >= JMP && i.instruction <= JB) ||
                          (i.instruction >= JAE && i.instruction <= JNS)))
                x64_dynamic_stack = true;
            switch (i.instruction) {
            case DONE:
                if (!object && uses_std)
                    outgoing = std::max<size_t>(outgoing, 32);
                break;
            case PUSH:
                high_water = std::max(high_water, ++depth);
                break;
            case POP:
                if (depth) --depth;
                else x64_dynamic_stack = true;
                break;
            case STACK_SUB:
            case STACK_LOAD:
            case STACK_STORE:
                x64_dynamic_stack = true;
                break;
            case PRINT:
            case STRING_PRINT:
            case INVOKE: {
                // printf includes the format. snprintf also takes a buffer and capacity.
                const size_t extra = i.instruction == STRING_PRINT ? 2 : i.instruction == PRINT ? 1 : 0;
                size_t count = i.vop.size() + !i.op2.op.empty() + !i.op3.op.empty() + extra;
                size_t streams = is_stdio_name(i.op1.op) + is_stdio_name(i.op2.op) + is_stdio_name(i.op3.op);
                for (const auto &arg : i.vop)
                    streams += is_stdio_name(arg.op);
                outgoing = std::max(outgoing, 8 * (std::max<size_t>(4, count) + streams));
                break;
            }
            case CALL: {
                auto entry = x64_parameters.find(getMangledName(i.op1));
                size_t count = entry == x64_parameters.end() ? 0 : entry->second.size();
                outgoing = std::max(outgoing, std::max<size_t>(4, count) * 8);
                break;
            }
            case ALLOC: case REALLOC: case FREE: case GETLINE: case TO_INT: case EXIT:
                outgoing = std::max<size_t>(outgoing, 32);
                break;
            default:
                break;
            }
            if (is_stdio_name(i.op1.op) || is_stdio_name(i.op2.op) || is_stdio_name(i.op3.op))
                outgoing = std::max<size_t>(outgoing, 32);
            if (i.instruction == LOAD || i.instruction == STORE || i.instruction == STACK_SUB)
                simple_leaf = false;
        }
        if (depth)
            x64_dynamic_stack = true;
        x64_analyzeRegAlloc(first, end, simple_leaf && !outgoing);
        x64_locals.clear();
        size_t local_bytes = 0;
        std::unordered_set<std::string> seen;
        if (!main_entry && !x64_dynamic_stack) {
            for (size_t n = first; n < end && targets[n].empty(); ++n) {
                const auto &i = inc[n];
                if (i.instruction != MOV)
                    break;
                seen.insert(i.op2.op);
                auto it = x64_var_owner.find(getMangledName(i.op1));
                if (seen.insert(i.op1.op).second && it != x64_var_owner.end() && it->second == first &&
                    (getVariable(i.op1.op).type == VarType::VAR_INTEGER ||
                     getVariable(i.op1.op).type == VarType::VAR_FLOAT)) {
                    auto &slot = x64_locals[i.op1.op];
                    if (!x64_reg_vars.contains(i.op1.op)) {
                        slot = std::to_string(outgoing + local_bytes) + "(%rsp)";
                        local_bytes += 8;
                    }
                }
            }
        }
        auto redundant_saves = x64_dynamic_stack ? std::unordered_set<size_t>{} : x64_redundantSaves(first, end, targets, true);
        if (!main_entry && !x64_dynamic_stack && x64_isolated_foreign_calls &&
            std::none_of(inc.begin() + first, inc.begin() + end,
                [&](const Instruction &i) { return i.instruction == CALL && !x64_isolatedCall(i); })) {
            std::vector<std::string> candidates;
            const auto prefix = name + ".";
            for (const auto &[key, value] : vars) {
                const auto var = key.starts_with(prefix) ? key.substr(prefix.size()) : key;
                Operand op;
                op.op = var;
                const auto symbol = getMangledName(var);
                auto owner = x64_var_owner.find(symbol);
                if (!x64_locals.contains(var) && owner != x64_var_owner.end() && owner->second == first &&
                    (value.type == VarType::VAR_INTEGER || value.type == VarType::VAR_FLOAT) &&
                    x64_privateValue(op) && x64_deadAfter(symbol, first, first, end, redundant_saves))
                    candidates.push_back(var);
            }
            std::sort(candidates.begin(), candidates.end());
            for (const auto &var : candidates) {
                auto &slot = x64_locals[var];
                if (!x64_reg_vars.contains(var)) {
                    slot = std::to_string(outgoing + local_bytes) + "(%rsp)";
                    local_bytes += 8;
                }
            }
        }
        if (!redundant_saves.empty()) {
            depth = high_water = 0;
            for (size_t n = first; n < end; ++n) {
                if (redundant_saves.contains(n))
                    continue;
                if (inc[n].instruction == PUSH)
                    high_water = std::max(high_water, ++depth);
                if (inc[n].instruction == POP)
                    --depth;
            }
        }
        if (!outgoing && !high_water && local_bytes <= 32 && x64_reg_save_order.empty() && !x64_dynamic_stack) {
            size_t offset = 8;
            for (auto &[var, slot] : x64_locals) {
                if (!slot.empty()) {
                    slot = std::to_string(offset) + "(%rsp)";
                    offset += 8;
                }
            }
            local_bytes = 0;
        }
        x64_push_depth = 0;
        x64_spill_end = outgoing + local_bytes + high_water * 8;
        x64_call_area_size = x64_dynamic_stack ? 0 : x64_spill_end;
        const size_t saves = x64_reg_save_order.size() + x64_dynamic_stack;
        if ((outgoing || x64_call_area_size || saves) && (8 + saves * 8 + x64_call_area_size) % 16)
            x64_call_area_size += 8;
        x64_call_area_reserved = !x64_dynamic_stack;

        return redundant_saves;
    }

    std::unordered_set<size_t> Program::x64_redundantSaves(size_t first, size_t end,
            const std::vector<std::vector<std::string>> &targets, bool drop_dead) {
        std::unordered_set<size_t> redundant;
        std::vector<std::pair<size_t, size_t>> candidates;
        for (size_t n = first; n < end; ++n) {
            if (inc[n].instruction != CALL || !targets[n].empty())
                continue;
            const bool isolated = x64_isolatedCall(inc[n]);
            const auto callee = x64_call_access.find(getMangledName(inc[n].op1));
            size_t saves_end = n;
            std::unordered_set<std::string> arguments;
            if (isolated) {
                while (saves_end > first && inc[saves_end - 1].instruction == MOV && targets[saves_end - 1].empty())
                    arguments.insert(getMangledName(inc[--saves_end].op1));
            }
            for (size_t k = 1; k <= saves_end - first && n + k < end; ++k) {
                const auto &push = inc[saves_end - k];
                const auto &pop = inc[n + k];
                if (push.instruction != PUSH || pop.instruction != POP || !targets[n + k].empty())
                    break;
                const auto value = getMangledName(push.op1);
                const bool private_value = x64_privateValue(push.op1);
                const bool untouched = (private_value && (isolated ||
                    (callee != x64_call_access.end() && !callee->second.contains(value)))) ||
                    x64_locals.contains(push.op1.op);
                if ((untouched || (drop_dead && private_value)) && getVariable(push.op1.op).type != VarType::VAR_STRING &&
                    value == getMangledName(pop.op1)) {
                    if (untouched && !arguments.contains(value)) {
                        redundant.insert(saves_end - k);
                        redundant.insert(n + k);
                    } else if (drop_dead && private_value) {
                        candidates.emplace_back(saves_end - k, n + k);
                    }
                }
                if (!targets[saves_end - k].empty())
                    break;
            }
        }
        auto ignored = redundant;
        for (const auto &[push, pop] : candidates) {
            ignored.insert(push);
            ignored.insert(pop);
        }
        for (const auto &[push, pop] : candidates) {
            if (x64_deadAfter(getMangledName(inc[pop].op1), pop + 1, first, end, ignored)) {
                redundant.insert(push);
                redundant.insert(pop);
            }
        }
        return redundant;
    }

    void Program::x64_emitFunction(std::ostream &out, const std::string &symbol, size_t first, size_t end,
                                   bool main_entry, bool uses_std, const std::vector<std::vector<std::string>> &targets) {
        const auto redundant_saves = x64_planFrame(first, end, main_entry, uses_std, targets);
        out << "\t.p2align 4, 0x90\n";
        if (main_entry)
            out << "\t.globl main\n";
        auto params = x64_parameters.find(symbol);
        std::string body = symbol;
        if (params != x64_parameters.end()) {
            size_t count = params->second.size();
            size_t area = count > 4 ? ((count * 8 + 7) / 16) * 16 + 8 : 0;
            body += "$native";
            if (area)
                out << "\t.seh_proc " << symbol << "\n";
            out << symbol << ":\n";
            if (area) {
                x64_allocate_frame(out, area);
                out << "\t.seh_stackalloc " << area << "\n\t.seh_endprologue\n";
            }
            for (size_t k = 0; k < count; ++k) {
                const auto &arg = params->second[k];
                auto type = getVariable(arg.op).type;
                if (k < 4)
                    out << (type == VarType::VAR_FLOAT ? "\tmovsd " : "\tmovq ")
                        << getMangledName(arg) << "(%rip), " << x64_getRegisterByIndex(k, type) << "\n";
                else
                    out << "\tmovq " << getMangledName(arg) << "(%rip), %r10\n\tmovq %r10, " << k * 8 << "(%rsp)\n";
            }
            if (area)
                out << "\tcall " << body << "\n\taddq $" << area << ", %rsp\n\tret\n\t.seh_endproc\n";
        }
        out << "\t.seh_proc " << body << "\n" << body << ":\n";
        if (x64_dynamic_stack)
            out << "\tpushq %rbp\n\t.seh_pushreg %rbp\n";
        x64_emitSaveRegs(out);
        if (x64_call_area_size) {
            x64_allocate_frame(out, x64_call_area_size);
            out << "\t.seh_stackalloc " << x64_call_area_size << "\n";
        }
        if (x64_dynamic_stack)
            out << "\tmovq %rsp, %rbp\n\t.seh_setframe %rbp, 0\n";
        out << "\t.seh_endprologue\n";
        if (main_entry && uses_std) {
            size_t area = x64_reserve_call_area(out, 0);
            out << "\tcall set_program_args\n";
            x64_release_call_area(out, area);
        }
        x64_emitReloadRegs(out, main_entry);
        if (!main_entry && isVariable("rax") && getVariable("rax").type == VarType::VAR_INTEGER) {
            Operand result;
            result.op = "rax";
            x64_emitStoreVar(out, "%rax", result);
        }
        if (params != x64_parameters.end()) {
            for (size_t k = 0; k < params->second.size(); ++k) {
                const auto &dest = inc[first++].op1;
                auto type = getVariable(dest.op).type;
                auto reg = x64_getRegisterByIndex(k, type);
                if (k >= 4) {
                    size_t saves = x64_reg_save_order.size() + x64_dynamic_stack;
                    size_t offset = x64_call_area_size + (saves + 1 + k) * 8;
                    reg = type == VarType::VAR_FLOAT ? "%xmm4" : "%rax";
                    out << (type == VarType::VAR_FLOAT ? "\tmovsd " : "\tmovq ") << offset << "(%rsp), " << reg << "\n";
                }
                if (type == VarType::VAR_FLOAT)
                    out << "\tmovsd " << reg << ", " << x64_memory(dest) << "\n";
                else
                    x64_emitStoreVar(out, reg, dest);
            }
        }
        x64_emitBody(out, symbol, first, end, targets, redundant_saves);
        x64_call_area_reserved = false;
        x64_locals.clear();
    }

    void Program::x64_emitBody(std::ostream &out, const std::string &symbol, size_t first, size_t end,
                               const std::vector<std::vector<std::string>> &targets,
                               const std::unordered_set<size_t> &redundant_saves) {
        size_t paired_division = end;
        size_t native_test = end;
        const auto params = x64_parameters.find(symbol);
        const size_t entry = first - (params == x64_parameters.end() ? 0 : params->second.size());
        bool adjacent_native_returns = true;
        for (size_t n = first; n < end; ++n) {
            if (inc[n].instruction == RETURN &&
                (n == first || inc[n - 1].instruction != INVOKE || !targets[n].empty())) {
                adjacent_native_returns = false;
                break;
            }
        }
        std::unordered_map<std::string, int64_t> checked;
        auto dead = [&](const Operand &op, size_t next) {
            return x64_privateValue(op) && x64_deadAfter(getMangledName(op), next, entry, end, redundant_saves);
        };
        auto flags_dead = [&](size_t next) { return x64_deadAfter("", next, entry, end, redundant_saves); };
        auto emit_result = [&](const std::string &reg, const Operand &result, size_t &n, bool safe_join = false) {
            if (n + 1 < end && (targets[n + 1].empty() || safe_join)) {
                const auto &copy = inc[n + 1];
                if (copy.instruction == MOV && getMangledName(copy.op2) == getMangledName(result) &&
                    getVariable(copy.op1.op).type == VarType::VAR_INTEGER && dead(result, n + 2)) {
                    x64_emitStoreVar(out, reg, copy.op1);
                    checked.erase(copy.op1.op);
                    ++n;
                    return;
                }
            }
            x64_emitStoreVar(out, reg, result);
        };
        auto emit_cmp = [&](const Instruction &cmp, size_t n) {
            if (n == native_test) {
                out << "\ttestl %eax, %eax\n";
                last_cmp_type = CMP_INTEGER;
            } else {
                x64_gen_cmp(out, cmp);
            }
        };
        auto emit_invoke = [&](const Instruction &invoke, size_t n) {
            const auto *signature = native::find_mxvk_signature(invoke.op1.op);
            if (adjacent_native_returns && signature && signature->int_result && n + 3 < end && targets[n + 1].empty() &&
                targets[n + 2].empty() && targets[n + 3].empty()) {
                const auto &result = inc[n + 1];
                const auto &cmp = inc[n + 2];
                const auto branch = inc[n + 3].instruction;
                if (result.instruction == RETURN && cmp.instruction == CMP && cmp.op2.op == "0" &&
                    (branch == JE || branch == JNE || branch == JZ || branch == JNZ) &&
                    getMangledName(result.op1) == getMangledName(cmp.op1) &&
                    isVariable(result.op1.op) && getVariable(result.op1.op).type == VarType::VAR_INTEGER &&
                    dead(result.op1, n + 3)) {
                    native_test = n + 2;
                    checked.erase(result.op1.op);
                }
            }
            x64_gen_invoke(out, invoke, native_test == end || native_test != n + 2);
        };
        bool needs_trap = false;
        size_t checked_successor = end;
        std::vector<std::pair<std::string, std::vector<std::string>>> tables;
        bool unreachable = false;
        for (size_t n = first; n < end; ++n) {
            for (const auto &label : targets[n])
                out << "." << label << ":\n";
            if (!targets[n].empty())
                unreachable = false;
            if (!targets[n].empty() && n != checked_successor)
                checked.clear();
            if (unreachable || redundant_saves.contains(n) || (native_test != end && n + 1 == native_test))
                continue;
            if (!x64_dynamic_stack && x64_matchBounds(n, end, targets)) {
                const auto &index = inc[n].op1.op;
                int64_t limit = std::stoll(inc[n + 2].op2.op);
                bool private_index = x64_locals.contains(index);
                bool overwrites_flags = inc[n + 5].instruction == LOAD || inc[n + 5].instruction == STORE;
                if (!private_index || !checked.contains(index) || checked.at(index) > limit || !overwrites_flags) {
                    x64_gen_cmp(out, inc[n + 2]);
                    out << "\tja " << symbol << "$oob\n";
                }
                if (private_index)
                    checked[index] = limit;
                if (targets[n + 5].size() == 1 && x64_branch_uses.at(inc[n + 3].op1.op) == 1)
                    checked_successor = n + 5;
                n += 4;
                needs_trap = x64_bounds_trap = true;
                continue;
            }
            const auto &i = inc[n];
            checked.erase(i.op1.op);
            if (paired_division != end && n + 1 == paired_division)
                continue;
            if (n == paired_division) {
                emit_result("%rdx", i.op1, n);
                paired_division = end;
                continue;
            }
            auto same = [&](const Operand &a, const Operand &b) { return getMangledName(a) == getMangledName(b); };
            if (i.instruction == CALL) {
                std::unordered_set<std::string> restored;
                for (size_t k = n + 1; k < end && targets[k].empty() && inc[k].instruction == POP; ++k) {
                    if (!redundant_saves.contains(k))
                        restored.insert(getMangledName(inc[k].op1));
                }
                for (const auto &[var, reg] : x64_reg_vars) {
                    Operand op;
                    op.op = var;
                    if (dead(op, n + 1))
                        restored.insert(getMangledName(op));
                }
                const bool can_elide_rax = x64_isolated_foreign_calls && isVariable("rax") &&
                    !getVariable("rax").is_global && !x64_uncached.contains(getMangledName("rax"));
                x64_gen_call(out, i, restored,
                             !can_elide_rax || !x64_fresh_rax.contains(getMangledName(i.op1)),
                             !can_elide_rax || !x64_deadAfter(getMangledName("rax"), n + 1, entry, end,
                                                            redundant_saves, &x64_fresh_rax));
                continue;
            }
            if (i.instruction == INVOKE && i.op1.op != "exit") {
                emit_invoke(i, n);
                continue;
            }
            if (i.instruction == RETURN && n + 1 < end && targets[n + 1].empty() &&
                getVariable(i.op1.op).type == VarType::VAR_INTEGER && !last_call_returns_owned_ptr) {
                // Keep limit - (native_result - base) in the Win64 argument
                // register. Only discard the intermediate if both successors
                // are done with it, and never cross an alternate entry point.
                if (adjacent_native_returns && n + 5 < end && inc[n + 1].instruction == SUB &&
                    inc[n + 2].instruction == MOV && inc[n + 3].instruction == SUB &&
                    inc[n + 4].instruction == CMP && x64_condition(inc[n + 5].instruction) &&
                    targets[n + 2].empty() && targets[n + 3].empty() && targets[n + 4].empty() &&
                    targets[n + 5].empty()) {
                    const auto &delta = inc[n + 1];
                    const auto &init = inc[n + 2];
                    const auto &diff = inc[n + 3];
                    const auto &cmp = inc[n + 4];
                    int64_t limit;
                    if (delta.op3.op.empty() && diff.op3.op.empty() && same(delta.op1, i.op1) &&
                        same(diff.op2, i.op1) && same(diff.op1, init.op1) && same(cmp.op1, init.op1) &&
                        !same(init.op1, i.op1) && !same(delta.op2, i.op1) && cmp.op2.op == "0" &&
                        x64_integer_literal(init.op2, limit) && isVariable(delta.op2.op) &&
                        getVariable(delta.op2.op).type == VarType::VAR_INTEGER && isVariable(init.op1.op) &&
                        getVariable(init.op1.op).type == VarType::VAR_INTEGER && dead(i.op1, n + 4)) {
                        const auto base = x64_reg_vars.find(delta.op2.op);
                        out << "\tsubq " << (base == x64_reg_vars.end() ? x64_memory(delta.op2) : base->second)
                            << ", %rax\n";
                        x64_loadIntegerImmediate(out, init.op2, "%rcx");
                        out << "\tsubq %rax, %rcx\n";
                        x64_emitStoreVar(out, "%rcx", init.op1);
                        checked.erase(init.op1.op);
                        n += 3;
                        continue;
                    }
                }
                emit_result("%rax", i.op1, n);
                continue;
            }
            if (i.instruction == MOV && i.op2.type == OperandType::OP_CONSTANT && i.op2.op == "0" &&
                x64_reg_vars.contains(i.op1.op) && flags_dead(n + 1)) {
                const auto reg = x64_register32(x64_reg_vars.at(i.op1.op));
                out << "\txorl " << reg << ", " << reg << "\n";
                continue;
            }
            if (i.instruction == MOV && n + 1 < end && targets[n + 1].empty() &&
                isVariable(i.op1.op) && getVariable(i.op1.op).type == VarType::VAR_INTEGER) {
                const auto &next = inc[n + 1];
                if (next.instruction == MOV && same(next.op2, i.op1) &&
                    getVariable(next.op1.op).type == VarType::VAR_INTEGER && dead(i.op1, n + 2) &&
                    (n + 2 == end || inc[n + 2].instruction != NOT)) {
                    Instruction copy = i;
                    copy.op1 = next.op1;
                    x64_gen_mov(out, copy);
                    checked.erase(copy.op1.op);
                    ++n;
                    continue;
                }
                int64_t immediate;
                if (inc[n + 1].instruction == INVOKE && x64_integer_literal(i.op2, immediate)) {
                    Instruction invoke = inc[n + 1];
                    bool folded = false;
                    auto fold = [&](Operand &arg) {
                        if (same(arg, i.op1)) {
                            arg = i.op2;
                            folded = true;
                        }
                    };
                    fold(invoke.op2);
                    fold(invoke.op3);
                    for (auto &arg : invoke.vop)
                        fold(arg);
                    if (folded) {
                        if (!dead(i.op1, n + 2))
                            x64_gen_mov(out, i);
                        emit_invoke(invoke, n + 1);
                        ++n;
                        continue;
                    }
                }
                if (n + 2 < end && targets[n + 2].empty()) {
                    const auto &arith = inc[n + 1];
                    const auto &copy = inc[n + 2];
                    if ((arith.instruction == ADD || arith.instruction == SUB) && arith.op3.op.empty() &&
                        same(arith.op1, i.op1) && x64_integer_literal(arith.op2, immediate) &&
                        immediate >= INT32_MIN && immediate <= INT32_MAX && copy.instruction == MOV &&
                        same(copy.op2, i.op1) && same(copy.op1, i.op2) &&
                        getVariable(copy.op1.op).type == VarType::VAR_INTEGER && dead(i.op1, n + 3)) {
                        Instruction update = arith;
                        update.op1 = copy.op1;
                        x64_generateInstruction(out, update);
                        checked.erase(copy.op1.op);
                        n += 2;
                        continue;
                    }
                }
                if (n + 3 < end && targets[n + 2].empty() && targets[n + 3].empty() &&
                    inc[n + 1].instruction == NOT && same(inc[n + 1].op1, i.op1) &&
                    inc[n + 2].instruction == CMP && same(inc[n + 2].op1, i.op1) &&
                    inc[n + 2].op2.op == "0" && isVariable(i.op2.op) &&
                    getVariable(i.op2.op).type == VarType::VAR_INTEGER) {
                    const auto &branch = inc[n + 3];
                    if ((branch.instruction == JE || branch.instruction == JNE ||
                         branch.instruction == JZ || branch.instruction == JNZ) &&
                        flags_dead(n + 4) && flags_dead(labels.at(branch.op1.op).first)) {
                        const bool needs_value = !dead(i.op1, n + 3);
                        auto reg = x64_reg_vars.find(i.op2.op);
                        if (reg != x64_reg_vars.end())
                            out << "\ttestq " << reg->second << ", " << reg->second << "\n";
                        else
                            out << "\tcmpq $0, " << x64_memory(i.op2) << "\n";
                        if (needs_value) {
                            out << "\tsete %al\n\tmovzbl %al, %eax\n";
                            x64_emitStoreVar(out, "%rax", i.op1);
                        }
                        out << (branch.instruction == JE || branch.instruction == JZ ? "\tjnz ." : "\tjz .")
                            << branch.op1.op << "\n";
                        last_cmp_type = CMP_INTEGER;
                        n += 3;
                        continue;
                    }
                }
            }
            if (x64_printPair(n, end, targets)) {
                auto frame = x64_reserve_call_area(out, 0);
                x64_generateLoadVar(out, getVariable(i.op2.op).type, "%rdx", i.op2);
                out << "\tleaq .Lmx_print_line(%rip), %rcx\n\tcall printf\n";
                x64_release_call_area(out, frame);
                ++n;
                continue;
            }
            auto integer_cmp = [&](const Instruction &cmp) {
                auto integer = [&](const Operand &operand) {
                    int64_t literal;
                    return isVariable(operand.op) ? getVariable(operand.op).type == VarType::VAR_INTEGER
                                                  : x64_integer_literal(operand, literal);
                };
                return cmp.instruction == CMP && integer(cmp.op1) && integer(cmp.op2);
            };
            if (paired_division == end && n + 7 < end && integer_cmp(i) && integer_cmp(inc[n + 2])) {
                const auto &b1 = inc[n + 1];
                const auto &b2 = inc[n + 3];
                const auto &fall = inc[n + 4];
                const auto &jump = inc[n + 5];
                const auto &taken = inc[n + 6];
                const bool is_or = fall.op2.op == "0" && taken.op2.op == "1";
                const bool is_and = fall.op2.op == "1" && taken.op2.op == "0";
                if ((is_or || is_and) && x64_condition(b1.instruction) && x64_condition(b2.instruction) &&
                    b1.op1.op == b2.op1.op && fall.instruction == MOV && jump.instruction == JMP &&
                    taken.instruction == MOV && same(fall.op1, taken.op1) &&
                    getVariable(fall.op1.op).type == VarType::VAR_INTEGER &&
                    targets[n + 1].empty() && targets[n + 2].empty() && targets[n + 3].empty() &&
                    targets[n + 4].empty() && targets[n + 5].empty() &&
                    targets[n + 6].size() == 1 && targets[n + 6][0] == b1.op1.op &&
                    x64_branch_uses.at(b1.op1.op) == 2 && labels.at(jump.op1.op).first == n + 7 &&
                    flags_dead(n + 7)) {
                    emit_cmp(i, n);
                    out << "\tset" << x64_condition(b1.instruction, is_and) << " %dl\n";
                    x64_gen_cmp(out, inc[n + 2]);
                    out << "\tset" << x64_condition(b2.instruction, is_and) << " %al\n";
                    out << (is_and ? "\tandb %dl, %al\n" : "\torb %dl, %al\n");
                    out << "\tmovzbl %al, %eax\n";
                    checked.clear();
                    n += 6;
                    emit_result("%rax", fall.op1, n, targets[n + 1].size() == 1 &&
                        x64_branch_uses.at(jump.op1.op) == 1);
                    continue;
                }
            }
            if (i.instruction == CMP && n + 2 < end && targets[n + 1].empty()) {
                const auto &branch = inc[n + 1];
                int64_t lhs, rhs;
                bool take;
                if (x64_integer_literal(i.op1, lhs) && x64_integer_literal(i.op2, rhs) &&
                    x64_constantBranch(branch.instruction, lhs, rhs, take)) {
                    auto to = labels.find(branch.op1.op);
                    if (to != labels.end()) {
                        size_t next = take ? to->second.first : n + 2;
                        if (next < end && (inc[next].instruction == CMP || inc[next].instruction == FCMP ||
                            inc[next].instruction == EXIT || inc[next].instruction == DONE)) {
                            if (take)
                                out << "\tjmp ." << branch.op1.op << "\n";
                            ++n;
                            continue;
                        }
                    }
                }
            }
            if (i.instruction == MOV && n + 1 < end && targets[n + 1].empty()) {
                const auto &mul = inc[n + 1];
                int64_t factor;
                if (mul.instruction == MUL && mul.op3.op.empty() && getMangledName(i.op1) == getMangledName(mul.op1) &&
                    getMangledName(i.op1) != getMangledName(mul.op2) && x64_integer_literal(i.op2, factor) &&
                    factor >= INT32_MIN && factor <= INT32_MAX && isVariable(mul.op2.op) &&
                    getVariable(i.op1.op).type == VarType::VAR_INTEGER && getVariable(mul.op2.op).type == VarType::VAR_INTEGER) {
                    auto dest = x64_reg_vars.find(i.op1.op);
                    std::string reg = dest == x64_reg_vars.end() ? "%rax" : dest->second;
                    x64_emitLoadVar(out, reg, mul.op2);
                    out << "\timulq $" << factor << ", " << reg << "\n";
                    x64_emitStoreVar(out, reg, i.op1);
                    ++n;
                    continue;
                }
            }
            if (paired_division == end && i.instruction == MOV) {
                paired_division = x64_pairedDivision(n, end, targets);
                if (paired_division != end) {
                    const auto &division = inc[++n];
                    x64_emitLoadVar(out, "%rax", i.op2);
                    x64_loadIntegerImmediate(out, division.op2, "%rcx");
                    out << "\tcqto\n\tidivq %rcx\n";
                    if (division.instruction == MOD)
                        out << "\txchgq %rax, %rdx\n";
                    emit_result("%rax", division.op1, n);
                    continue;
                }
            }
            if (i.instruction == CMP && n + 4 < end && isVariable(i.op1.op) &&
                getVariable(i.op1.op).type == VarType::VAR_INTEGER &&
                (!isVariable(i.op2.op) ? !x64_real_literal(i.op2) : getVariable(i.op2.op).type == VarType::VAR_INTEGER)) {
                const char *cc = x64_condition(inc[n + 1].instruction);
                if (cc && n + 5 < end && inc[n + 2].instruction == MOV && inc[n + 3].instruction == JMP &&
                    inc[n + 4].instruction == MOV && inc[n + 2].op2.op == "0" && inc[n + 4].op2.op == "1" &&
                    getMangledName(inc[n + 2].op1) == getMangledName(inc[n + 4].op1) &&
                    getVariable(inc[n + 2].op1.op).type == VarType::VAR_INTEGER &&
                    targets[n + 1].empty() && targets[n + 2].empty() && targets[n + 3].empty() &&
                    targets[n + 4].size() == 1 && targets[n + 4][0] == inc[n + 1].op1.op &&
                    x64_branch_uses.at(inc[n + 1].op1.op) == 1 &&
                    labels.at(inc[n + 3].op1.op).first == n + 5) {
                    emit_cmp(i, n);
                    out << "\tset" << cc << " %al\n\tmovzbl %al, %eax\n";
                    const auto &dest = inc[n + 2].op1;
                    const auto &join = inc[n + 3].op1.op;
                    checked.clear();
                    n += 4;
                    emit_result("%rax", dest, n, targets[n + 1].size() == 1 && x64_branch_uses.at(join) == 1);
                    continue;
                }
                std::vector<std::string> cases;
                size_t next = n;
                while (next + 1 < end && inc[next].instruction == CMP && inc[next + 1].instruction == JE &&
                       (next == n || targets[next].empty()) && targets[next + 1].empty() &&
                       getMangledName(inc[next].op1) == getMangledName(i.op1) &&
                       inc[next].op2.op == std::to_string(cases.size())) {
                    cases.push_back("." + inc[next + 1].op1.op);
                    next += 2;
                }
                if (cases.size() >= 4 && next < end && targets[next].empty() && inc[next].instruction == JMP) {
                    std::string table = symbol + "$cases" + std::to_string(n);
                    x64_emitLoadVar(out, "%rax", i.op1);
                    out << "\tcmpq $" << cases.size() - 1 << ", %rax\n\tja ." << inc[next].op1.op << "\n";
                    out << "\tleaq " << table << "(%rip), %rcx\n\tmovslq (%rcx,%rax,4), %rdx\n";
                    out << "\taddq %rcx, %rdx\n\tcmpq %rax, %rax\n\tjmp *%rdx\n";
                    tables.emplace_back(table, std::move(cases));
                    n = next;
                    continue;
                }
            }
            if (n == native_test)
                emit_cmp(i, n);
            else
                x64_generateInstruction(out, inc[n]);
            unreachable = i.instruction == JMP || i.instruction == EXIT || i.instruction == RET ||
                          i.instruction == DONE || (i.instruction == INVOKE && i.op1.op == "exit");
        }
        if (needs_trap)
            out << symbol << "$oob:\n\tcall " << name << "$bounds_exit\n\tint3\n";
        out << "\t.seh_endproc\n";
        if (!tables.empty()) {
            out << ".section .rdata\n\t.p2align 2\n";
            for (const auto &[table, cases] : tables) {
                out << table << ":\n";
                for (const auto &target : cases)
                    out << "\t.long " << target << " - " << table << "\n";
            }
            out << ".text\n";
        }
    }

    bool Program::x64_printPair(size_t n, size_t end, const std::vector<std::vector<std::string>> &targets) {
        if (n + 2 >= end || !targets[n + 1].empty())
            return false;
        const auto &first = inc[n];
        const auto &second = inc[n + 1];
        const auto next = inc[n + 2].instruction;
        return first.instruction == PRINT && second.instruction == PRINT && first.op3.op.empty() &&
               second.op2.op.empty() && second.op3.op.empty() && first.vop.empty() && second.vop.empty() &&
               (next == PRINT || next == DONE || next == INVOKE || next == EXIT) &&
               x64_readonly.contains(getMangledName(first.op1)) && x64_readonly.contains(getMangledName(second.op1)) &&
               getVariable(first.op1.op).var_value.str_value == "%s" &&
               getVariable(second.op1.op).var_value.str_value == "\n" && isVariable(first.op2.op) &&
               (getVariable(first.op2.op).type == VarType::VAR_STRING || getVariable(first.op2.op).type == VarType::VAR_POINTER);
    }

    void Program::x64_generateCode(const Platform &, bool, std::ostream &out) {
        this->add_standard();
        bool uses_std_module = false;
        for (const auto &e : external) {
            if (e.mod == "std") {
                uses_std_module = true;
                break;
            }
        }

        x64_float_pool.clear();
        x64_heap_arrays.clear();
        x64_locals.clear();
        x64_isolated_foreign_calls = !object;
        x64_foreign_units.clear();
        const auto qualified_name = name + ".";
        const auto native_prefix = name + "_";
        auto references_unit = [&](const Operand &op) {
            return op.object == name || op.op.starts_with(qualified_name) || op.op.starts_with(native_prefix);
        };
        auto references_root = [&](auto &visit, const Program &unit) -> bool {
            x64_foreign_units.insert(unit.name);
            return std::any_of(unit.inc.begin(), unit.inc.end(), [&](const Instruction &i) {
                return references_unit(i.op1) || references_unit(i.op2) || references_unit(i.op3) ||
                       std::any_of(i.vop.begin(), i.vop.end(), references_unit);
            }) || std::any_of(unit.objects.begin(), unit.objects.end(), [&](const auto &child) {
                return child && visit(visit, *child);
            });
        };
        if (x64_isolated_foreign_calls)
            x64_isolated_foreign_calls = std::none_of(objects.begin(), objects.end(), [&](const auto &unit) {
                return unit && references_root(references_root, *unit);
            });
        std::unordered_set<std::string> escaped;
        for (const auto &i : inc) {
            if (i.instruction == ALLOC && !object && !getVariable(i.op1.op).is_global)
                x64_heap_arrays.insert(getMangledName(i.op1));
            if (i.instruction != ALLOC && i.instruction != FREE)
                escaped.insert(getMangledName(i.op1));
            if (i.instruction != LOAD && i.instruction != STORE)
                escaped.insert(getMangledName(i.op2));
            escaped.insert(getMangledName(i.op3));
            for (const auto &op : i.vop)
                escaped.insert(getMangledName(op));
        }
        for (const auto &nm : escaped)
            x64_heap_arrays.erase(nm);

        x64_readonly.clear();
        for (const auto &[var, value] : vars) {
            if (!object && !value.is_global && (value.type == VarType::VAR_FLOAT ||
                (value.type == VarType::VAR_STRING && value.var_value.buffer_size == 0)))
                x64_readonly.insert(getMangledName(var));
        }
        auto first_print_argument = [&](const Instruction &i) {
            if (i.instruction != PRINT || !isVariable(i.op1.op) ||
                !x64_readonly.contains(getMangledName(i.op1)) ||
                getVariable(i.op1.op).var_value.str_value != "%s")
                return false;
            const auto format = getMangledName(i.op1);
            auto uses_format = [&](const Operand &op) { return getMangledName(op) == format; };
            return std::none_of(inc.begin(), inc.end(), [&](const Instruction &other) {
                return (other.instruction != PRINT && uses_format(other.op1)) ||
                       uses_format(other.op2) || uses_format(other.op3) ||
                       std::any_of(other.vop.begin(), other.vop.end(), uses_format);
            });
        };
        for (const auto &i : inc) {
            if (i.instruction != PRINT && i.instruction != CMP && i.instruction != FCMP)
                x64_readonly.erase(getMangledName(i.op1));
            auto check_operand = [&](const Operand &op, bool read_string) {
                if (op.op.empty() || !isVariable(op.op))
                    return;
                if (i.instruction == LEA || i.instruction == STORE || (!read_string && getVariable(op.op).type == VarType::VAR_STRING))
                    x64_readonly.erase(getMangledName(op));
            };
            const bool read_string = i.instruction == INVOKE &&
                (i.op1.op == "strlen" || i.op1.op == "strcmp" || i.op1.op == "puts");
            check_operand(i.op2, first_print_argument(i) || read_string ||
                (i.instruction == INVOKE && i.op1.op == "mxvk_open_window"));
            check_operand(i.op3, read_string);
            for (const auto &op : i.vop)
                check_operand(op, read_string);
        }

        std::map<size_t, std::string> entries;
        std::vector<std::vector<std::string>> targets(inc.size() + 1);
        for (const auto &[label, location] : labels) {
            if (location.second)
                entries.emplace(location.first, name + "_" + label);
            else
                targets.at(location.first).push_back(label);
        }
        x64_call_access.clear();
        x64_unused_call_inputs.clear();
        x64_uncached.clear();
        x64_parameters.clear();
        x64_branch_uses.clear();
        x64_bounds_trap = false;
        x64_var_owner.clear();
        const size_t shared = inc.size();
        size_t owner = 0;
        for (size_t n = 0; n < inc.size(); ++n) {
            if (entries.contains(n))
                owner = n;
            const auto &i = inc[n];
            if ((i.instruction >= JMP && i.instruction <= JB) || (i.instruction >= JAE && i.instruction <= JNS))
                ++x64_branch_uses[i.op1.op];
            auto record = [&](const Operand &op, bool address_taken) {
                if (op.op.empty() || !isVariable(op.op))
                    return;
                const auto symbol = getMangledName(op);
                if (address_taken || op.op.find('.') != std::string::npos || symbol != getMangledName(op.op))
                    x64_uncached.insert(symbol);
                auto [it, inserted] = x64_var_owner.emplace(symbol, owner);
                if ((!inserted && it->second != owner) || address_taken || object ||
                    op.op == "rax" || getVariable(op.op).is_global || op.op.find('.') != std::string::npos)
                    it->second = shared;
            };
            record(i.op1, false);
            record(i.op2, i.instruction == LEA);
            record(i.op3, false);
            for (const auto &op : i.vop)
                record(op, false);
        }
        for (const auto &[first, symbol] : entries) {
            std::unordered_set<std::string> assigned;
            for (size_t n = first; n < inc.size() && targets[n].empty(); ++n) {
                const auto &i = inc[n];
                if ((n != first && entries.contains(n)) || i.instruction != MOV ||
                    !isVariable(i.op2.op) || is_stdio_name(i.op2.op) || i.op2.op == "rax" ||
                    assigned.contains(getMangledName(i.op2)) || i.op1.op == i.op2.op)
                    break;
                auto dest = x64_var_owner.find(getMangledName(i.op1));
                if (dest == x64_var_owner.end() || dest->second != first)
                    break;
                auto type = getVariable(i.op2.op).type;
                if ((type != VarType::VAR_INTEGER && type != VarType::VAR_FLOAT && type != VarType::VAR_POINTER) ||
                    getVariable(i.op1.op).type != type)
                    break;
                x64_parameters[symbol].push_back(i.op2);
                assigned.insert(getMangledName(i.op1));
            }
        }
        for (auto it = entries.begin(); it != entries.end(); ++it) {
            auto next = std::next(it);
            size_t end = next == entries.end() ? inc.size() : next->first;
            std::unordered_set<std::string> access{getMangledName("rax")};
            auto ignored = x64_isolated_foreign_calls ? x64_redundantSaves(it->first, end, targets)
                                                      : std::unordered_set<size_t>{};
            bool direct = true;
            for (size_t n = it->first; direct && n < end; ++n) {
                if (ignored.contains(n))
                    continue;
                const auto &i = inc[n];
                switch (i.instruction) {
                case MOV: case CMP: case FCMP: case RET: case ADD: case SUB:
                case MUL: case DIV: case MOD: case NEG: case NOT: case XOR: case AND: case OR:
                    break;
                case INVOKE: case RETURN: case PRINT: case PUSH: case POP:
                    direct = x64_isolated_foreign_calls;
                    break;
                case CALL:
                    direct = x64_isolatedCall(i);
                    break;
                default:
                    direct = (i.instruction >= JMP && i.instruction <= JB) ||
                             (i.instruction >= JAE && i.instruction <= JNS);
                }
                for (const Operand *op : {&i.op1, &i.op2, &i.op3}) {
                    if (!op->op.empty() && isVariable(op->op)) {
                        access.insert(getMangledName(*op));
                        if (is_stdio_name(op->op))
                            direct = false;
                    }
                }
                for (const auto &op : i.vop)
                    if (isVariable(op.op))
                        access.insert(getMangledName(op));
            }
            if (direct)
                x64_call_access.emplace(it->second, std::move(access));
        }
        if (x64_isolated_foreign_calls) {
            for (auto it = entries.begin(); it != entries.end(); ++it) {
                const auto access = x64_call_access.find(it->second);
                if (access == x64_call_access.end())
                    continue;
                const auto next = std::next(it);
                size_t end = next == entries.end() ? inc.size() : next->first;
                auto ignored = x64_redundantSaves(it->first, end, targets);
                auto &unused = x64_unused_call_inputs[it->second];
                for (const auto &value : access->second) {
                    if (value != getMangledName("rax") && !x64_uncached.contains(value) &&
                        x64_deadAfter(value, it->first, it->first, end, ignored, nullptr, true))
                        unused.insert(value);
                }
            }
        }
        x64_analyzeRax();
        std::ostringstream code;
        if (!object) {
            size_t end = entries.empty() ? inc.size() : entries.begin()->first;
            x64_emitFunction(code, "main", 0, end, true, uses_std_module, targets);
        }
        for (auto it = entries.begin(); it != entries.end(); ++it) {
            auto next = std::next(it);
            size_t end = next == entries.end() ? inc.size() : next->first;
            x64_emitFunction(code, it->second, it->first, end, false, uses_std_module, targets);
        }
        if (x64_bounds_trap) {
            auto trap = name + "$bounds_exit";
            code << "\t.seh_proc " << trap << "\n" << trap << ":\n";
            code << "\tsubq $40, %rsp\n\t.seh_stackalloc 40\n\t.seh_endprologue\n";
            if (uses_std_module)
                code << "\tcall free_program_args\n";
            code << "\tmovl $1, %ecx\n\tcall exit\n\tint3\n\t.seh_endproc\n";
        }

        const auto body = code.str();
        auto symbol_char = [](unsigned char c) { return std::isalnum(c) || c == '_' || c == '.' || c == '$'; };
        std::unordered_set<std::string> referenced;
        for (size_t start = 0, end = 0; start < body.size(); start = end) {
            if (!symbol_char(body[start]) || body[start] == '$') {
                end = start + 1;
                continue;
            }
            end = start + 1;
            while (end < body.size() && symbol_char(body[end]))
                ++end;
            referenced.insert(body.substr(start, end - start));
        }
        std::vector<std::string> var_names;
        const bool address_sensitive = std::any_of(inc.begin(), inc.end(), [&](const Instruction &i) {
            return i.instruction == LEA && isVariable(i.op2.op) && getVariable(i.op2.op).type != VarType::VAR_STRING;
        });
        for (const auto &[var, value] : vars)
            if (object || address_sensitive || value.is_global || value.type == VarType::VAR_POINTER ||
                (value.type == VarType::VAR_STRING && value.var_value.buffer_size > 0) ||
                referenced.contains(getMangledName(var)))
                var_names.push_back(var);
        std::sort(var_names.begin(), var_names.end());

        auto emit_data = [&](bool readonly) {
            for (bool strings : {false, true}) {
                for (const auto &key : var_names) {
                    const auto &var = vars.at(key);
                    const auto symbol = getMangledName(key);
                    const auto type = var.type;
                    if ((type == VarType::VAR_STRING) != strings || x64_readonly.contains(symbol) != readonly)
                        continue;
                    if (type == VarType::VAR_FLOAT)
                        out << "\t" << symbol << ": .quad 0x" << std::hex
                            << std::bit_cast<uint64_t>(var.var_value.float_value) << std::dec << "\n";
                    else if (type == VarType::VAR_INTEGER || type == VarType::VAR_BYTE)
                        out << "\t" << symbol << (type == VarType::VAR_INTEGER ? ": .quad " : ": .byte ")
                            << var.var_value.int_value << "\n";
                    else if (strings && var.var_value.buffer_size == 0)
                        out << "\t" << symbol << ": .asciz \"" << escapeNewLines(var.var_value.str_value) << "\"\n";
                }
            }
        };
        out << ".section .data\n";
        emit_data(false);
        if (!x64_readonly.empty() || referenced.contains(".Lmx_print_line")) {
            out << ".section .rdata\n\t.p2align 3\n";
            emit_data(true);
            if (referenced.contains(".Lmx_print_line"))
                out << ".Lmx_print_line: .asciz \"%s\\n\"\n";
        }
        out << ".section .bss\n";
        for (const auto &key : var_names) {
            const auto &var = vars.at(key);
            const auto symbol = getMangledName(key);
            if (var.type == VarType::VAR_POINTER)
                out << "\t.comm " << symbol << ", 8\n";
            else if (var.type == VarType::VAR_STRING && var.var_value.buffer_size > 0)
                out << "\t.comm " << symbol << ", " << var.var_value.buffer_size << "\n";
            const bool scalar = var.type == VarType::VAR_INTEGER || var.type == VarType::VAR_FLOAT ||
                                var.type == VarType::VAR_BYTE;
            if ((scalar && base != nullptr && (var.is_global || object)) ||
                (object && (var.type == VarType::VAR_STRING || var.type == VarType::VAR_POINTER)))
                out << "\t.globl " << symbol << "\n";
        }

        out << ".section .text\n";
        for (const auto &[label, location] : labels)
            if (location.second)
                out << "\t.globl " << name + "_" + label << "\n";
        std::set<std::string> declared;
        if (referenced.contains("__acrt_iob_func"))
            declared.insert("__acrt_iob_func");
        for (const auto &e : external) {
            const auto symbol = e.module ? e.name : e.name.find('.') != std::string::npos
                ? getMangledName(e.name) : e.mod + "_" + e.name;
            if (referenced.contains(symbol))
                declared.insert(symbol);
        }
        for (const auto &symbol : declared)
            out << "\t.extern " << symbol << "\n";
        out << body;
        if (!x64_float_pool.empty()) {
            out << ".section .rdata\n\t.p2align 3\n";
            for (const auto &[bits, index] : x64_float_pool)
                out << ".Lmx_real_" << index << ": .quad 0x" << std::hex << bits << std::dec << "\n";
        }

#ifndef __EMSCRIPTEN__
        if (this->object == false && std::none_of(inc.begin(), inc.end(), [](const Instruction &i) { return i.instruction == DONE; }))
            throw mx::Exception("Program missing done to signal completion.\n");
#endif

        out << "\n\n";

        std::string mainFunc = " Object";
        if (root_name == name)
            mainFunc = " Program";
        std::cout << Col("MXVM: Compiled: ", mx::Color::BRIGHT_BLUE) << name << ".s" << mainFunc << Col(" platform: ", mx::Color::BRIGHT_CYAN) << "Windows" << "\n";
    }

    void Program::x64_gen_done(std::ostream &out, const Instruction &) {
        bool uses_std_module = false;
        for (const auto &e : external) {
            if (e.mod == "std") {
                uses_std_module = true;
                break;
            }
        }

        if (uses_std_module && !this->object) {
            x64_emitFlushRegs(out);
            size_t total = x64_reserve_call_area(out, 0);
            out << "\tcall free_program_args\n";
            x64_release_call_area(out, total);
        }

        out << "\txor %eax, %eax\n";
        x64_emitRestoreRegs(out);
        out << "\tret\n";
    }

    void Program::x64_gen_ret(std::ostream &out, const Instruction &) {
        x64_emitFlushRegs(out);
        if (isVariable("rax") && getVariable("rax").type == VarType::VAR_INTEGER) {
            Operand rax_op;
            rax_op.op = "rax";
            x64_emitLoadVar(out, "%rax", rax_op);
        }
        x64_emitRestoreRegs(out);
        out << "\tret\n";
    }

    void Program::x64_gen_return(std::ostream &out, const Instruction &i) {
        if (isVariable(i.op1.op)) {
            Variable &v = getVariable(i.op1.op);
            if (this->last_call_returns_owned_ptr) {
                v.var_value.owns = true;
                this->last_call_returns_owned_ptr = false;
            }
            if (v.type == VarType::VAR_FLOAT)
                out << "\tmovsd %xmm0, " << x64_memory(i.op1) << "\n";
            else
                x64_emitStoreVar(out, "%rax", i.op1);
        } else
            throw mx::Exception("return requires variable");
    }

    void Program::x64_gen_neg(std::ostream &out, const Instruction &i) {
        if (isVariable(i.op1.op)) {
            Variable &v = getVariable(i.op1.op);
            if (v.type == VarType::VAR_INTEGER) {
                x64_generateLoadVar(out, VarType::VAR_INTEGER, "%rcx", i.op1);
                out << "\tnegq %rcx\n";
                x64_emitStoreVar(out, "%rcx", i.op1);
            } else if (v.type == VarType::VAR_FLOAT) {
                x64_generateLoadVar(out, VarType::VAR_FLOAT, "%xmm0", i.op1);
                out << "\txorpd %xmm1, %xmm1\n";
                out << "\tsubsd %xmm0, %xmm1\n";
                out << "\tmovsd %xmm1, " << x64_memory(i.op1) << "\n";
            } else
                throw mx::Exception("neg requires float or integer");
        } else
            throw mx::Exception("neg requires variable");
    }

    void Program::x64_gen_lea(std::ostream &out, const Instruction &i) {
        if (!isVariable(i.op1.op))
            throw mx::Exception("LEA destination must be a variable");
        if (!isVariable(i.op2.op))
            throw mx::Exception("LEA source must be a variable");

        // Flush source register to memory before taking its address
        auto it = x64_reg_vars.find(i.op2.op);
        if (it != x64_reg_vars.end()) {
            out << "\tmovq " << it->second << ", " << x64_memory(i.op2) << "\n";
        }

        out << "\tleaq " << x64_memory(i.op2) << ", %rax\n";
        x64_emitStoreVar(out, "%rax", i.op1);
        getVariable(i.op1.op).var_value.owns = false;
    }

    void Program::x64_generateInstruction(std::ostream &out, const Instruction &i) {

        if (i.instruction < JMP || i.instruction > JNS) {
            last_cmp_type = CMP_NONE;
        }
        switch (i.instruction) {
        case ADD:
            x64_gen_arth(out, "add", i);
            break;
        case SUB:
            x64_gen_arth(out, "sub", i);
            break;
        case MUL:
            x64_gen_arth(out, "mul", i);
            break;
        case STRING_PRINT: {
            auto args = native::string_print_args(*this, i);
            x64_generateFunctionCall(out, "snprintf", args);
            break;
        }
        case PRINT:
            x64_gen_print(out, i);
            break;
        case EXIT:
            x64_gen_exit(out, i);
            break;
        case MOV:
            x64_gen_mov(out, i);
            break;
        case JMP:
        case JE:
        case JNE:
        case JL:
        case JLE:
        case JG:
        case JGE:
        case JZ:
        case JNZ:
        case JA:
        case JB:
            x64_gen_jmp(out, i);
            break;
        case CMP:
            x64_gen_cmp(out, i);
            break;
        case ALLOC:
            x64_gen_alloc(out, i);
            break;
        case FREE:
            x64_gen_free(out, i);
            break;
        case REALLOC:
            x64_gen_realloc(out, i);
            break;
        case LOAD:
            x64_gen_load(out, i);
            break;
        case STORE:
            x64_gen_store(out, i);
            break;
        case RET:
            x64_gen_ret(out, i);
            break;
        case CALL:
            x64_gen_call(out, i);
            break;
        case DONE:
            x64_gen_done(out, i);
            break;
        case AND:
            x64_gen_bitop(out, "and", i);
            break;
        case OR:
            x64_gen_bitop(out, "or", i);
            break;
        case XOR:
            x64_gen_bitop(out, "xor", i);
            break;
        case NOT:
            x64_gen_not(out, i);
            break;
        case DIV:
            x64_gen_div(out, i);
            break;
        case MOD:
            x64_gen_mod(out, i);
            break;
        case PUSH:
            x64_gen_push(out, i);
            break;
        case POP:
            x64_gen_pop(out, i);
            break;
        case STACK_LOAD:
            x64_gen_stack_load(out, i);
            break;
        case STACK_STORE:
            x64_gen_stack_store(out, i);
            break;
        case STACK_SUB:
            x64_gen_stack_sub(out, i);
            break;
        case GETLINE:
            x64_gen_getline(out, i);
            break;
        case TO_INT:
            x64_gen_to_int(out, i);
            break;
        case TO_FLOAT:
            x64_gen_to_float(out, i);
            break;
        case INVOKE:
            x64_gen_invoke(out, i);
            break;
        case RETURN:
            x64_gen_return(out, i);
            break;
        case NEG:
            x64_gen_neg(out, i);
            break;
        case FCMP:
            x64_gen_fcmp(out, i);
            break;
        case JAE:
            x64_gen_jae(out, i);
            break;
        case JBE:
            x64_gen_jbe(out, i);
            break;
        case JC:
            x64_gen_jc(out, i);
            break;
        case JNC:
            x64_gen_jnc(out, i);
            break;
        case JP:
            x64_gen_jp(out, i);
            break;
        case JNP:
            x64_gen_jnp(out, i);
            break;
        case JO:
            x64_gen_jo(out, i);
            break;
        case JNO:
            x64_gen_jno(out, i);
            break;
        case JS:
            x64_gen_js(out, i);
            break;
        case JNS:
            x64_gen_jns(out, i);
            break;
        case LEA:
            x64_gen_lea(out, i);
            break;
        default:
            throw mx::Exception("Windows x64: unsupported instruction " + i.toString());
        }
    }

    void Program::x64_gen_invoke(std::ostream &out, const Instruction &i, bool extend_result) {
        if (i.op1.op.empty())
            throw mx::Exception("invoke requires instruction name");
        std::vector<Operand> op;
        op.push_back(i.op1);
        if (!i.op2.op.empty())
            op.push_back(i.op2);
        if (!i.op3.op.empty())
            op.push_back(i.op3);
        for (const auto &vx : i.vop)
            if (!vx.op.empty())
                op.push_back(vx);
        x64_generateInvokeCall(out, op, extend_result);
    }

    void Program::x64_gen_call(std::ostream &out, const Instruction &i,
                               const std::unordered_set<std::string> &restored, bool load_rax, bool store_rax) {
        if (!isFunctionValid(i.op1.op))
            throw mx::Exception("Function not found");
        std::string target = getMangledName(i.op1);
        auto touched = x64_call_access.find(target);
        auto *access = touched == x64_call_access.end() ? nullptr : &touched->second;
        if (!x64_isolatedCall(i)) {
            auto unused = x64_unused_call_inputs.find(target);
            if (access && unused != x64_unused_call_inputs.end() && !restored.empty()) {
                auto flushed = *access;
                for (const auto &symbol : restored)
                    if (unused->second.contains(symbol))
                        flushed.erase(symbol);
                x64_emitFlushRegs(out, &flushed);
            } else {
                x64_emitFlushRegs(out, access);
            }
        }
        if (load_rax && isVariable("rax") && getVariable("rax").type == VarType::VAR_INTEGER) {
            Operand rax_op;
            rax_op.op = "rax";
            x64_emitLoadVar(out, "%rax", rax_op);
        }
        auto params = x64_parameters.find(target);
        size_t count = params == x64_parameters.end() ? 0 : params->second.size();
        size_t total = x64_reserve_call_area(out, count > 4 ? (count - 4) * 8 : 0);
        if (params != x64_parameters.end()) {
            for (size_t k = 0; k < params->second.size(); ++k) {
                const auto &arg = params->second[k];
                auto type = getVariable(arg.op).type;
                if (k < 4) {
                    x64_generateLoadVar(out, type, x64_getRegisterByIndex(k, type), arg);
                } else {
                    std::string reg = type == VarType::VAR_FLOAT ? "%xmm5" : "%r10";
                    x64_generateLoadVar(out, type, reg, arg);
                    out << (type == VarType::VAR_FLOAT ? "\tmovsd " : "\tmovq ") << reg << ", " << 8 * k << "(%rsp)\n";
                }
            }
            target += "$native";
        }
        out << "\tcall " << target << "\n";
        x64_release_call_area(out, total);
        if (store_rax && isVariable("rax") && getVariable("rax").type == VarType::VAR_INTEGER) {
            Operand rax_op;
            rax_op.op = "rax";
            out << "\tmovq %rax, " << x64_memory(rax_op) << "\n";
        }
        if (!x64_isolatedCall(i))
            x64_emitReloadRegs(out, false, access, restored);
    }
    void Program::x64_gen_alloc(std::ostream &out, const Instruction &i) {
        if (!isVariable(i.op1.op))
            throw mx::Exception("ALLOC destination must be a variable");
        Variable &v = getVariable(i.op1.op);
        if (v.type != VarType::VAR_POINTER)
            throw mx::Exception("ALLOC destination must be a pointer");

        if (!i.op3.op.empty()) {
            if (isVariable(i.op3.op)) {
                x64_emitLoadVar(out, "%rcx", i.op3);
            } else {
                out << "\tmovq $" << i.op3.op << ", %rcx\n";
            }
        } else {
            out << "\tmovq $1, %rcx\n";
        }

        if (!i.op2.op.empty()) {
            if (isVariable(i.op2.op)) {
                x64_emitLoadVar(out, "%rdx", i.op2);
            } else {
                out << "\tmovq $" << i.op2.op << ", %rdx\n";
            }
        } else {
            out << "\tmovq $8, %rdx\n";
        }

        size_t total = x64_reserve_call_area(out, 0);
        out << "\tcall calloc\n";
        x64_release_call_area(out, total);

        x64_emitStoreVar(out, "%rax", i.op1);
        v.var_value.owns = true;
    }

    /**
     * @brief Generate Win64 x86-64 native code for REALLOC
     *
     * Uses the Win64 calling convention (rcx = ptr, rdx = size) for the
     * C realloc() call.  Shadow space is reserved.  Registers are
     * flushed/reloaded around the call.
     */
    void Program::x64_gen_realloc(std::ostream &out, const Instruction &i) {
        if (!isVariable(i.op1.op))
            throw mx::Exception("REALLOC destination must be a variable");
        Variable &v = getVariable(i.op1.op);
        if (v.type != VarType::VAR_POINTER)
            throw mx::Exception("REALLOC destination must be a pointer");

        x64_emitFlushRegs(out);

        // %rcx = existing ptr (first arg to realloc on Win x64)
        out << "\tmovq " << x64_memory(i.op1) << ", %rcx\n";

        // Compute new total size = count * elemSize
        if (!i.op3.op.empty()) {
            if (isVariable(i.op3.op)) {
                x64_emitLoadVar(out, "%rax", i.op3);
            } else {
                out << "\tmovq $" << i.op3.op << ", %rax\n";
            }
        } else {
            out << "\tmovq $1, %rax\n";
        }

        if (!i.op2.op.empty()) {
            if (isVariable(i.op2.op)) {
                x64_emitLoadVar(out, "%r8", i.op2);
            } else {
                out << "\tmovq $" << i.op2.op << ", %r8\n";
            }
        } else {
            out << "\tmovq $8, %r8\n";
        }

        const int label = error_label_count++;
        out << "\ttestq %r8, %r8\n\tjle .realloc_done_" << label << "\n";
        out << "\ttestq %rax, %rax\n\tjs .realloc_done_" << label << "\n";
        out << "\tjz .realloc_zero_" << label << "\n";
        out << "\timulq %r8, %rax\n\tjo .realloc_done_" << label << "\n";
        out << "\tmovq %rax, %rdx\n"; // %rdx = new size (second arg)

        size_t total = x64_reserve_call_area(out, 0);
        out << "\tcall realloc\n";
        x64_release_call_area(out, total);

        out << "\ttest %rax, %rax\n";
        out << "\tjz .realloc_done_" << label << "\n";
        x64_emitStoreVar(out, "%rax", i.op1);
        out << "\tjmp .realloc_done_" << label << "\n";
        out << ".realloc_zero_" << label << ":\n";
        total = x64_reserve_call_area(out, 0);
        out << "\tcall free\n";
        x64_release_call_area(out, total);
        x64_emitStoreVarImm(out, "0", i.op1);
        out << ".realloc_done_" << label << ":\n";
        v.var_value.owns = true;
        x64_emitReloadRegs(out);
    }

    void Program::x64_gen_free(std::ostream &out, const Instruction &i) {
        if (!isVariable(i.op1.op))
            throw mx::Exception("FREE argument must be a variable");
        Variable &v = getVariable(i.op1.op);
        if (v.type != VarType::VAR_POINTER)
            throw mx::Exception("FREE argument must be a pointer");

        out << "\tmovq " << x64_memory(i.op1) << ", %rcx\n";
        out << "\ttest %rcx, %rcx\n";
        out << "\tjz 1f\n";
        size_t total = x64_reserve_call_area(out, 0);
        out << "\tcall free\n";
        x64_release_call_area(out, total);
        out << "\tmovq $0, " << x64_memory(i.op1) << "\n";
        out << "1:\n";
        v.var_value.owns = false;
    }

    void Program::x64_gen_mov(std::ostream &out, const Instruction &i) {
        if (!isVariable(i.op1.op)) {
            throw mx::Exception("MOV first operand must be a variable");
        }
        Variable &dest = getVariable(i.op1.op);

        if (isVariable(i.op2.op)) {
            Variable &src = getVariable(i.op2.op);
            if (dest.type == VarType::VAR_INTEGER && src.type == VarType::VAR_FLOAT) {
                out << "\tmovsd " << x64_memory(i.op2) << ", %xmm0\n";
                out << "\tcvttsd2si %xmm0, %rax\n";
                x64_emitStoreVar(out, "%rax", i.op1);
            } else if (dest.type == VarType::VAR_FLOAT && src.type == VarType::VAR_INTEGER) {
                x64_emitLoadVar(out, "%rax", i.op2);
                out << "\tcvtsi2sd %rax, %xmm0\n";
                out << "\tmovsd %xmm0, " << x64_memory(i.op1) << "\n";
            } else if (dest.type == src.type) {

                if (dest.type == VarType::VAR_FLOAT) {
                    x64_generateLoadVar(out, VarType::VAR_FLOAT, "%xmm0", i.op2);
                    out << "\tmovsd %xmm0, " << x64_memory(i.op1) << "\n";
                } else if (dest.type == VarType::VAR_BYTE) {
                    x64_generateLoadVar(out, VarType::VAR_BYTE, "%rax", i.op2);
                    out << "\tmovb %al, " << x64_memory(i.op1) << "\n";
                } else {
                    auto src_it = x64_reg_vars.find(i.op2.op);
                    auto dst_it = x64_reg_vars.find(i.op1.op);
                    if (src_it != x64_reg_vars.end()) {
                        x64_emitStoreVar(out, src_it->second, i.op1);
                    } else if (dst_it != x64_reg_vars.end()) {
                        x64_generateLoadVar(out, dest.type, dst_it->second, i.op2);
                    } else {
                        x64_generateLoadVar(out, dest.type, "%rax", i.op2);
                        x64_emitStoreVar(out, "%rax", i.op1);
                    }
                }
            } else {

                if (dest.type == VarType::VAR_FLOAT) {
                    if (src.type == VarType::VAR_INTEGER || src.type == VarType::VAR_BYTE) {
                        x64_generateLoadVar(out, src.type, "%rax", i.op2);
                        out << "\tcvtsi2sdq %rax, %xmm0\n";
                        out << "\tmovsd %xmm0, " << x64_memory(i.op1) << "\n";
                    } else {
                        throw mx::Exception("MOV: unsupported conversion to float");
                    }
                } else if (src.type == VarType::VAR_FLOAT) {
                    if (dest.type == VarType::VAR_INTEGER || dest.type == VarType::VAR_BYTE) {
                        x64_generateLoadVar(out, VarType::VAR_FLOAT, "%xmm0", i.op2);
                        out << "\tcvttsd2siq %xmm0, %rax\n";
                        if (dest.type == VarType::VAR_BYTE) {
                            out << "\tmovb %al, " << x64_memory(i.op1) << "\n";
                        } else {
                            x64_emitStoreVar(out, "%rax", i.op1);
                        }
                    } else {
                        throw mx::Exception("MOV: unsupported conversion from float");
                    }
                } else if (dest.type == VarType::VAR_POINTER && src.type == VarType::VAR_STRING) {
                    out << "\tleaq " << getMangledName(i.op2.op) << "(%rip), %rax\n";
                    out << "\tmovq %rax, " << getMangledName(i.op1.op) << "(%rip)\n";
                    getVariable(i.op1.op).var_value.owns = false;
                } else {
                    x64_generateLoadVar(out, src.type, "%rax", i.op2);
                    if (dest.type == VarType::VAR_BYTE) {
                        out << "\tmovb %al, " << x64_memory(i.op1) << "\n";
                    } else {
                        x64_emitStoreVar(out, "%rax", i.op1);
                    }
                }
            }
        } else {
            if (dest.type == VarType::VAR_FLOAT) {
                double val = std::stod(i.op2.op);
                uint64_t bits;
                std::memcpy(&bits, &val, sizeof(bits));
                out << "\tmovq $" << bits << ", %rax\n";
                out << "\tmovq %rax, " << x64_memory(i.op1) << "\n";
            } else if (dest.type == VarType::VAR_BYTE) {
                out << "\tmovb $" << i.op2.op << ", " << x64_memory(i.op1) << "\n";
            } else {
                x64_emitStoreVarImm(out, i.op2.op, i.op1);
            }
        }
    }

    void Program::x64_gen_load(std::ostream &out, const Instruction &i) {
        if (!isVariable(i.op1.op))
            throw mx::Exception("LOAD dest must be variable");
        Variable &dest = getVariable(i.op1.op);
        if (!isVariable(i.op2.op))
            throw mx::Exception("LOAD source must be pointer variable");
        Variable &ptrVar = getVariable(i.op2.op);

        if (ptrVar.type != VarType::VAR_POINTER &&
            !(ptrVar.type == VarType::VAR_STRING && ptrVar.var_value.buffer_size > 0)) {
            throw mx::Exception("LOAD: invalid base type");
        }

        if (ptrVar.type == VarType::VAR_POINTER) {
            if (!x64_heap_arrays.contains(getMangledName(i.op2)))
                x64_emitFlushRegs(out);
            out << "\tmovq " << x64_memory(i.op2) << ", %rax\n";
        } else {
            out << "\tleaq " << x64_memory(i.op2) << ", %rax\n";
        }

        out << "\ttest %rax, %rax\n";
        out << "\tjz .null_ptr_error_" << error_label_count << "\n";

        size_t base_offset = 0;
        if (!i.op3.op.empty()) {
            if (isVariable(i.op3.op)) {
                x64_emitLoadVar(out, "%rcx", i.op3);
            } else {
                base_offset = std::stoll(i.op3.op);
                out << "\tmovq $" << base_offset << ", %rcx\n";
            }
        } else {
            out << "\txorq %rcx, %rcx\n";
        }

        if (!i.vop.empty() && !i.vop[0].op.empty()) {
            if (isVariable(i.vop[0].op)) {
                x64_emitLoadVar(out, "%r8", i.vop[0]);
                out << "\timulq %r8, %rcx\n";
                out << "\taddq %rcx, %rax\n";

                switch (dest.type) {
                case VarType::VAR_INTEGER:
                case VarType::VAR_POINTER:
                case VarType::VAR_EXTERN:
                    out << "\tmovq (%rax), %rdx\n";
                    x64_emitStoreVar(out, "%rdx", i.op1);
                    break;
                case VarType::VAR_FLOAT:
                    out << "\tmovsd (%rax), %xmm0\n";
                    out << "\tmovsd %xmm0, " << x64_memory(i.op1) << "\n";
                    break;
                case VarType::VAR_BYTE:
                    out << "\tmovzbq (%rax), %rdx\n";
                    out << "\tmovb %dl, " << x64_memory(i.op1) << "\n";
                    break;
                default:
                    throw mx::Exception("LOAD: unsupported destination type");
                }
            } else {
                size_t stride = static_cast<size_t>(std::stoll(i.vop[0].op, nullptr, 0));

                if (stride == 1 || stride == 2 || stride == 4 || stride == 8) {
                    switch (dest.type) {
                    case VarType::VAR_INTEGER:
                    case VarType::VAR_POINTER:
                    case VarType::VAR_EXTERN:
                        out << "\tmovq (%rax,%rcx," << stride << "), %rdx\n";
                        x64_emitStoreVar(out, "%rdx", i.op1);
                        break;
                    case VarType::VAR_FLOAT:
                        out << "\tmovsd (%rax,%rcx," << stride << "), %xmm0\n";
                        out << "\tmovsd %xmm0, " << x64_memory(i.op1) << "\n";
                        break;
                    case VarType::VAR_BYTE:
                        out << "\tmovzbq (%rax,%rcx," << stride << "), %rdx\n";
                        out << "\tmovb %dl, " << x64_memory(i.op1) << "\n";
                        break;
                    default:
                        throw mx::Exception("LOAD: unsupported destination type");
                    }
                } else {
                    out << "\timulq $" << stride << ", %rcx\n";
                    out << "\taddq %rcx, %rax\n";

                    switch (dest.type) {
                    case VarType::VAR_INTEGER:
                    case VarType::VAR_POINTER:
                    case VarType::VAR_EXTERN:
                        out << "\tmovq (%rax), %rdx\n";
                        x64_emitStoreVar(out, "%rdx", i.op1);
                        break;
                    case VarType::VAR_FLOAT:
                        out << "\tmovsd (%rax), %xmm0\n";
                        out << "\tmovsd %xmm0, " << x64_memory(i.op1) << "\n";
                        break;
                    case VarType::VAR_BYTE:
                        out << "\tmovzbq (%rax), %rdx\n";
                        out << "\tmovb %dl, " << x64_memory(i.op1) << "\n";
                        break;
                    default:
                        throw mx::Exception("LOAD: unsupported destination type");
                    }
                }
            }
        } else {
            switch (dest.type) {
            case VarType::VAR_INTEGER:
            case VarType::VAR_POINTER:
            case VarType::VAR_EXTERN:
                out << "\tmovq (%rax,%rcx,8), %rdx\n";
                x64_emitStoreVar(out, "%rdx", i.op1);
                break;
            case VarType::VAR_FLOAT:
                out << "\tmovsd (%rax,%rcx,8), %xmm0\n";
                out << "\tmovsd %xmm0, " << x64_memory(i.op1) << "\n";
                break;
            case VarType::VAR_BYTE:
                out << "\tmovzbq (%rax,%rcx,8), %rdx\n";
                out << "\tmovb %dl, " << x64_memory(i.op1) << "\n";
                break;
            default:
                throw mx::Exception("LOAD: unsupported destination type");
            }
        }

        out << ".null_ptr_error_" << error_label_count << ":\n";

        error_label_count++;
    }

    void Program::x64_gen_store(std::ostream &out, const Instruction &i) {
        if (!isVariable(i.op2.op)) {
            throw mx::Exception("STORE destination must be a variable");
        }

        Variable &ptrVar = getVariable(i.op2.op);
        if (ptrVar.type != VarType::VAR_POINTER &&
            !(ptrVar.type == VarType::VAR_STRING && ptrVar.var_value.buffer_size > 0)) {
            throw mx::Exception("STORE destination must be a pointer or string buffer");
        }

        if (ptrVar.type == VarType::VAR_POINTER) {
            if (!x64_heap_arrays.contains(getMangledName(i.op2)))
                x64_emitFlushRegs(out);
            out << "\tmovq " << x64_memory(i.op2) << ", %rcx\n";
        } else {
            out << "\tleaq " << x64_memory(i.op2) << ", %rcx\n";
        }

        out << "\ttest %rcx, %rcx\n";
        out << "\tjz .null_ptr_error_" << error_label_count << "\n";

        size_t base_offset = 0;
        if (!i.op3.op.empty()) {
            if (isVariable(i.op3.op)) {
                x64_emitLoadVar(out, "%rdx", i.op3);
            } else {
                base_offset = std::stoll(i.op3.op);
                out << "\tmovq $" << base_offset << ", %rdx\n";
            }
        } else {
            out << "\txorq %rdx, %rdx\n";
        }

        // Load source value into %rax / %xmm0 / %dl before computing final address
        // (so we don't clobber %rcx/%rdx during source load)
        bool src_is_var = isVariable(i.op1.op);
        VarType src_type = VarType::VAR_INTEGER;
        if (src_is_var) {
            Variable &src = getVariable(i.op1.op);
            src_type = src.type;
            switch (src.type) {
            case VarType::VAR_INTEGER:
            case VarType::VAR_POINTER:
            case VarType::VAR_EXTERN:
                x64_emitLoadVar(out, "%rax", i.op1);
                break;
            case VarType::VAR_STRING:
                out << "\tleaq " << x64_memory(i.op1) << ", %rax\n";
                break;
            case VarType::VAR_BYTE:
                out << "\tmovzbq " << x64_memory(i.op1) << ", %rax\n";
                break;
            case VarType::VAR_FLOAT:
                out << "\tmovsd " << x64_memory(i.op1) << ", %xmm0\n";
                break;
            default:
                throw mx::Exception("STORE: unsupported source type");
            }
        } else {
            if (i.op1.op.find('.') != std::string::npos ||
                i.op1.op.find('e') != std::string::npos ||
                i.op1.op.find('E') != std::string::npos) {
                double val = std::stod(i.op1.op);
                uint64_t bits;
                memcpy(&bits, &val, sizeof(bits));
                out << "\tmovq $" << bits << ", %rax\n";
            } else {
                out << "\tmovq $" << i.op1.op << ", %rax\n";
            }
        }

        if (!i.vop.empty() && !i.vop[0].op.empty()) {
            if (isVariable(i.vop[0].op)) {
                x64_emitLoadVar(out, "%r8", i.vop[0]);
                out << "\timulq %r8, %rdx\n";
                out << "\taddq %rdx, %rcx\n";

                if (src_is_var && src_type == VarType::VAR_FLOAT)
                    out << "\tmovsd %xmm0, (%rcx)\n";
                else if (src_is_var && src_type == VarType::VAR_BYTE)
                    out << "\tmovb %al, (%rcx)\n";
                else
                    out << "\tmovq %rax, (%rcx)\n";
            } else {
                size_t stride = static_cast<size_t>(std::stoll(i.vop[0].op, nullptr, 0));

                if (stride == 1 || stride == 2 || stride == 4 || stride == 8) {
                    if (src_is_var && src_type == VarType::VAR_FLOAT)
                        out << "\tmovsd %xmm0, (%rcx,%rdx," << stride << ")\n";
                    else if (src_is_var && src_type == VarType::VAR_BYTE)
                        out << "\tmovb %al, (%rcx,%rdx," << stride << ")\n";
                    else
                        out << "\tmovq %rax, (%rcx,%rdx," << stride << ")\n";
                } else {
                    out << "\timulq $" << stride << ", %rdx\n";
                    out << "\taddq %rdx, %rcx\n";

                    if (src_is_var && src_type == VarType::VAR_FLOAT)
                        out << "\tmovsd %xmm0, (%rcx)\n";
                    else if (src_is_var && src_type == VarType::VAR_BYTE)
                        out << "\tmovb %al, (%rcx)\n";
                    else
                        out << "\tmovq %rax, (%rcx)\n";
                }
            }
        } else {
            out << "\tshlq $3, %rdx\n";
            out << "\taddq %rdx, %rcx\n";

            if (src_is_var && src_type == VarType::VAR_FLOAT)
                out << "\tmovsd %xmm0, (%rcx)\n";
            else if (src_is_var && src_type == VarType::VAR_BYTE)
                out << "\tmovb %al, (%rcx)\n";
            else
                out << "\tmovq %rax, (%rcx)\n";
        }

        out << ".null_ptr_error_" << error_label_count << ":\n";

        // Reload cached registers after pointer store (memory may have changed)
        if (ptrVar.type == VarType::VAR_POINTER && !x64_heap_arrays.contains(getMangledName(i.op2))) {
            x64_emitReloadRegs(out);
        }

        error_label_count++;
    }

    void Program::x64_gen_to_int(std::ostream &out, const Instruction &i) {
        out << "\tleaq " << x64_memory(i.op2) << ", %rcx\n";
        size_t total = x64_reserve_call_area(out, 0);
        out << "\tcall atol\n";
        x64_release_call_area(out, total);
        x64_emitStoreVar(out, "%rax", i.op1);
    }

    void Program::x64_gen_to_float(std::ostream &out, const Instruction &i) {
        if (!isVariable(i.op1.op) || !isVariable(i.op2.op)) {
            throw mx::Exception("TO_FLOAT requires variable operands");
        }
        x64_generateLoadVar(out, VarType::VAR_INTEGER, "%rax", i.op2);
        out << "\tcvtsi2sdq %rax, %xmm0\n";
        out << "\tmovsd %xmm0, " << x64_memory(i.op1) << "\n";
    }

    void Program::x64_gen_div(std::ostream &out, const Instruction &i) {
        if (!isVariable(i.op1.op))
            throw mx::Exception("DIV: first must be variable");
        Variable &v = getVariable(i.op1.op);
        const Operand &lhs = i.op3.op.empty() ? i.op1 : i.op2;
        const Operand &rhs = i.op3.op.empty() ? i.op2 : i.op3;
        if (v.type == VarType::VAR_INTEGER) {
            x64_integerDivision(out, i, false);
        } else if (v.type == VarType::VAR_FLOAT) {
            x64_generateLoadVar(out, VarType::VAR_FLOAT, "%xmm0", lhs);
            bool literal = rhs.type == OperandType::OP_CONSTANT && !isVariable(rhs.op);
            if (literal && std::isnormal(std::stod(rhs.op))) {
                out << "\tdivsd " << x64_floatLiteral(rhs) << "(%rip), %xmm0\n";
            } else if (x64_readonly.contains(getMangledName(rhs)) && getVariable(rhs.op).type == VarType::VAR_FLOAT &&
                       std::isnormal(getVariable(rhs.op).var_value.float_value)) {
                out << "\tdivsd " << x64_memory(rhs) << ", %xmm0\n";
            } else {
                x64_generateLoadVar(out, VarType::VAR_FLOAT, "%xmm1", rhs);
                out << "\txorpd %xmm2, %xmm2\n\tucomisd %xmm2, %xmm1\n\tje 1f\n\tdivsd %xmm1, %xmm0\n\tjmp 2f\n1:\n\txorpd %xmm0, %xmm0\n2:\n";
            }
            out << "\tmovsd %xmm0, " << x64_memory(i.op1) << "\n";
        } else
            throw mx::Exception("DIV unsupported type");
    }

    void Program::x64_gen_mod(std::ostream &out, const Instruction &i) {
        if (!isVariable(i.op1.op))
            throw mx::Exception("MOD: first must be variable");
        if (getVariable(i.op1.op).type != VarType::VAR_INTEGER)
            throw mx::Exception("MOD int only");
        x64_integerDivision(out, i, true);
    }

    void Program::x64_integerDivision(std::ostream &out, const Instruction &i, bool remainder) {
        const Operand &lhs = i.op3.op.empty() ? i.op1 : i.op2;
        const Operand &rhs = i.op3.op.empty() ? i.op2 : i.op3;
        x64_generateLoadVar(out, VarType::VAR_INTEGER, "%rax", lhs);
        int64_t divisor;
        bool constant = x64_integer_literal(rhs, divisor);
        if (constant && divisor == 0) {
            out << "\txorl %eax, %eax\n";
        } else if (constant && divisor > 0 && std::has_single_bit(uint64_t(divisor)) &&
                   divisor <= (int64_t{1} << 31)) {
            if (divisor == 1) {
                if (remainder)
                    out << "\txorl %eax, %eax\n";
            } else {
                out << "\tcqto\n\tandl $" << divisor - 1 << ", %edx\n\taddq %rdx, %rax\n";
                if (remainder)
                    out << "\tandl $" << divisor - 1 << ", %eax\n\tsubq %rdx, %rax\n";
                else
                    out << "\tsarq $" << std::countr_zero(uint64_t(divisor)) << ", %rax\n";
            }
        } else {
            x64_generateLoadVar(out, VarType::VAR_INTEGER, "%rcx", rhs);
            if (!constant)
                out << "\ttestq %rcx, %rcx\n\tje 1f\n";
            out << "\tcqto\n\tidivq %rcx\n";
            if (remainder)
                out << "\tmovq %rdx, %rax\n";
            if (!constant)
                out << "\tjmp 2f\n1:\n\txorl %eax, %eax\n2:\n";
        }
        x64_emitStoreVar(out, "%rax", i.op1);
    }

    void Program::x64_gen_getline(std::ostream &out, const Instruction &i) {
        if (!isVariable(i.op1.op))
            throw mx::Exception("GETLINE: dest must be var");
        Variable &dest = getVariable(i.op1.op);
        if (dest.type != VarType::VAR_STRING || dest.var_value.buffer_size == 0)
            throw mx::Exception("GETLINE: needs string buffer");

        out << "\txor %ecx, %ecx\n";
        size_t t0 = x64_reserve_call_area(out, 0);
        out << "\tcall __acrt_iob_func\n";
        x64_release_call_area(out, t0);
        out << "\tmov %rax, %r8\n";

        out << "\tleaq " << x64_memory(i.op1) << ", %rcx\n";
        out << "\tmovq $" << dest.var_value.buffer_size << ", %rdx\n";
        size_t total = x64_reserve_call_area(out, 0);
        out << "\tcall fgets\n";
        x64_release_call_area(out, total);

        static size_t over_count = 0;
        out << "\ttest %rax, %rax\n";
        out << "\tje .over" << over_count << "\n";

        out << "\tleaq " << x64_memory(i.op1) << ", %rcx\n";
        size_t tlen = x64_reserve_call_area(out, 0);
        out << "\tcall strlen\n";
        x64_release_call_area(out, tlen);

        out << "\tmov %rax, %rcx\n";
        out << "\tcmp $0, %rax\n";
        out << "\tje .over" << over_count << "\n";
        out << "\tsub $1, %rcx\n";
        out << "\tleaq " << x64_memory(i.op1) << ", %rax\n";
        out << "\tcmpb $10, (%rax, %rcx, 1)\n\tjne .over" << over_count << "\n";
        out << "\tmovb $0, (%rax, %rcx, 1)\n";
        out << ".over" << over_count++ << ":\n";
    }

    void Program::x64_gen_bitop(std::ostream &out, const std::string &opc, const Instruction &i) {
        if (!isVariable(i.op1.op))
            throw mx::Exception("bitop first must be variable");
        if (getVariable(i.op1.op).type != VarType::VAR_INTEGER)
            throw mx::Exception("bitop int only");
        const Operand &lhs = i.op3.op.empty() ? i.op1 : i.op2;
        const Operand &rhs = i.op3.op.empty() ? i.op2 : i.op3;
        x64_generateLoadVar(out, VarType::VAR_INTEGER, "%rax", lhs);
        x64_generateLoadVar(out, VarType::VAR_INTEGER, "%rcx", rhs);
        out << "\t" << opc << "q %rcx, %rax\n";
        x64_emitStoreVar(out, "%rax", i.op1);
    }

    void Program::x64_gen_not(std::ostream &out, const Instruction &i) {
        if (!i.op1.op.empty()) {
            if (isVariable(i.op1.op)) {
                Variable &v = getVariable(i.op1.op);
                if (v.type != VarType::VAR_INTEGER)
                    throw mx::Exception("NOT int only");
                x64_generateLoadVar(out, VarType::VAR_INTEGER, "%rax", i.op1);
                out << "\ttestq %rax, %rax\n";
                out << "\tsete %al\n";
                out << "\tmovzbq %al, %rax\n";
                x64_emitStoreVar(out, "%rax", i.op1);
            } else
                throw mx::Exception("NOT requires variable");
        } else
            throw mx::Exception("NOT requires operand");
    }

    void Program::x64_gen_push(std::ostream &out, const Instruction &i) {
        std::string source = "%rax";
        if (isVariable(i.op1.op)) {
            auto &v = getVariable(i.op1.op);
            if (v.type == VarType::VAR_STRING)
                out << "\tleaq " << x64_memory(i.op1) << ", %rax\n";
            else if (v.type == VarType::VAR_INTEGER || v.type == VarType::VAR_POINTER ||
                     v.type == VarType::VAR_EXTERN || v.type == VarType::VAR_FLOAT) {
                auto reg = x64_reg_vars.find(i.op1.op);
                if (reg != x64_reg_vars.end())
                    source = reg->second;
                else
                    out << "\tmovq " << x64_memory(i.op1) << ", %rax\n";
            } else
                throw mx::Exception("PUSH supports int/pointer/string/float");
        } else if (i.op1.type == OperandType::OP_CONSTANT)
            out << "\tmovq $" << i.op1.op << ", %rax\n";
        else
            throw mx::Exception("PUSH requires var or const");
        if (x64_dynamic_stack)
            out << "\tpushq " << source << "\n";
        else
            out << "\tmovq " << source << ", " << x64_spill_end - 8 * ++x64_push_depth << "(%rsp)\n";
    }

    void Program::x64_gen_pop(std::ostream &out, const Instruction &i) {
        if (!isVariable(i.op1.op))
            throw mx::Exception("POP dest must be a variable");
        auto type = getVariable(i.op1.op).type;
        if (type != VarType::VAR_INTEGER && type != VarType::VAR_FLOAT &&
            type != VarType::VAR_POINTER && type != VarType::VAR_EXTERN)
            throw mx::Exception("POP supports int/pointer/float");
        auto reg = x64_reg_vars.find(i.op1.op);
        std::string dest = reg == x64_reg_vars.end() ? "%rax" : reg->second;
        if (x64_dynamic_stack)
            out << "\tpopq " << dest << "\n";
        else
            out << "\tmovq " << x64_spill_end - 8 * x64_push_depth-- << "(%rsp), " << dest << "\n";
        x64_emitStoreVar(out, dest, i.op1);
    }

    void Program::x64_gen_stack_sub(std::ostream &out, const Instruction &i) {
        if (!i.op1.op.empty()) {
            if (isVariable(i.op1.op))
                x64_emitLoadVar(out, "%rcx", i.op1);
            else /* constant */
                out << "\tmovq $" << i.op1.op << ", %rcx\n";
        } else {
            out << "\tmovq $1, %rcx\n";
        }
        out << "\tshl $3, %rcx\n";
        out << "\taddq %rcx, %rsp\n";


    }

    void Program::x64_gen_stack_load(std::ostream &out, const Instruction &i) {
        if (!isVariable(i.op1.op))
            throw mx::Exception("stack_load first arg variable");
        if (i.op2.op.empty())
            throw mx::Exception("stack_load requires index");
        x64_generateLoadVar(out, VarType::VAR_INTEGER, "%rax", i.op2);
        out << "\tmovq (%rsp, %rax, 8), %rcx\n";
        x64_emitStoreVar(out, "%rcx", i.op1);
    }

    void Program::x64_gen_stack_store(std::ostream &out, const Instruction &i) {
        if (!isVariable(i.op1.op))
            throw mx::Exception("stack_store first arg variable");
        if (i.op2.op.empty())
            throw mx::Exception("stack_store requires index");
        x64_generateLoadVar(out, VarType::VAR_INTEGER, "%rax", i.op2);
        x64_emitLoadVar(out, "%rcx", i.op1);
        out << "\tmovq %rcx, (%rsp, %rax, 8)\n";
    }

    void Program::x64_gen_print(std::ostream &out, const Instruction &i) {
        xmm_offset = 0;
        std::vector<Operand> args;
        args.push_back(i.op1);
        if (!i.op2.op.empty())
            args.push_back(i.op2);
        if (!i.op3.op.empty())
            args.push_back(i.op3);
        for (const auto &v : i.vop)
            if (!v.op.empty())
                args.push_back(v);
        x64_generateFunctionCall(out, "printf", args);
    }

    void Program::x64_gen_jmp(std::ostream &out, const Instruction &i) {
        if (!i.op1.op.empty()) {
            auto pos = labels.find(i.op1.op);
            if (pos == labels.end())
                throw mx::Exception("Jump must have valid label: " + i.op1.op);
            const char *m = nullptr;
            switch (i.instruction) {
            case JMP:
                m = "jmp";
                break;
            case JE:
                m = "je";
                break;
            case JNE:
                m = "jne";
                break;
            case JL:
                m = (last_cmp_type == CMP_FLOAT) ? "jb" : "jl";
                break;
            case JLE:
                m = (last_cmp_type == CMP_FLOAT) ? "jbe" : "jle";
                break;
            case JG:
                m = (last_cmp_type == CMP_FLOAT) ? "ja" : "jg";
                break;
            case JGE:
                m = (last_cmp_type == CMP_FLOAT) ? "jae" : "jge";
                break;
            case JZ:
                m = "jz";
                break;
            case JNZ:
                m = "jnz";
                break;
            case JA:
                m = "ja";
                break;
            case JB:
                m = "jb";
                break;
            default:
                break;
            }
            out << "\t" << m << " ." << i.op1.op << "\n";
        } else
            throw mx::Exception("Jump requires label");
    }

    void Program::x64_gen_cmp(std::ostream &out, const Instruction &i) {
        if (i.op2.op.empty())
            throw mx::Exception("CMP requires two operands");
        VarType t1 = x64_real_literal(i.op1) ? VarType::VAR_FLOAT : VarType::VAR_INTEGER;
        VarType t2 = x64_real_literal(i.op2) ? VarType::VAR_FLOAT : VarType::VAR_INTEGER;
        if (isVariable(i.op1.op))
            t1 = getVariable(i.op1.op).type;
        if (isVariable(i.op2.op))
            t2 = getVariable(i.op2.op).type;

        if (t1 == VarType::VAR_FLOAT || t2 == VarType::VAR_FLOAT) {
            if (t1 == VarType::VAR_FLOAT) {
                x64_generateLoadVar(out, VarType::VAR_FLOAT, "%xmm0", i.op1);
            } else {
                x64_generateLoadVar(out, VarType::VAR_INTEGER, "%rax", i.op1);
                out << "\tcvtsi2sdq %rax, %xmm0\n";
            }

            if (t2 == VarType::VAR_FLOAT) {
                x64_generateLoadVar(out, VarType::VAR_FLOAT, "%xmm1", i.op2);
            } else {
                x64_generateLoadVar(out, VarType::VAR_INTEGER, "%rax", i.op2);
                out << "\tcvtsi2sdq %rax, %xmm1\n";
            }

            out << "\tcomisd %xmm1, %xmm0\n";
            last_cmp_type = CMP_FLOAT;
        } else if (x64_reg_vars.contains(i.op1.op) && x64_reg_vars.contains(i.op2.op)) {
            out << "\tcmpq " << x64_reg_vars.at(i.op2.op) << ", " << x64_reg_vars.at(i.op1.op) << "\n";
            last_cmp_type = CMP_INTEGER;
        } else if (t1 == VarType::VAR_POINTER && (t2 == VarType::VAR_INTEGER || t2 == VarType::VAR_BYTE)) {
            x64_generateLoadVar(out, t1, "%rax", i.op1);
            x64_generateLoadVar(out, t2, "%rcx", i.op2);
            out << "\tcmpq %rcx, %rax\n";
            last_cmp_type = CMP_INTEGER;
        } else if (int64_t imm; isVariable(i.op1.op) && x64_integer_literal(i.op2, imm) &&
                   imm >= INT32_MIN && imm <= INT32_MAX) {
            auto ra = x64_reg_vars.find(i.op1.op);
            if (ra != x64_reg_vars.end()) {
                out << "\tcmpq $" << i.op2.op << ", " << ra->second << "\n";
            } else if (t1 == VarType::VAR_BYTE) {
                out << "\tmovzbq " << x64_memory(i.op1) << ", %rax\n";
                out << "\tcmpq $" << i.op2.op << ", %rax\n";
            } else {
                out << "\tcmpq $" << i.op2.op << ", " << x64_memory(i.op1) << "\n";
            }
            last_cmp_type = CMP_INTEGER;
        } else {
            x64_generateLoadVar(out, t1, "%rax", i.op1);
            x64_generateLoadVar(out, t2, "%rcx", i.op2);
            out << "\tcmpq %rcx, %rax\n";
            last_cmp_type = CMP_INTEGER;
        }
    }
    void Program::x64_gen_arth(std::ostream &out, std::string arth, const Instruction &i) {
        auto emitIntegerOp = [&](const Operand &lhs, const Operand &rhs, const Operand &dest) {
            const std::string op = (arth == "mul") ? "imul" : arth;
            auto dst = x64_reg_vars.find(dest.op);
            const std::string reg = dst == x64_reg_vars.end() ? "%rax" : dst->second;
            int64_t imm;
            const bool immediate = x64_integer_literal(rhs, imm) && imm >= INT32_MIN && imm <= INT32_MAX;
            if (immediate && lhs.op == dest.op && op != "imul" && dst == x64_reg_vars.end()) {
                out << "\t" << op << "q $" << imm << ", " << x64_memory(dest) << "\n";
                return;
            }
            std::string right;
            if (immediate) {
                right = "$" + rhs.op;
            } else if (isVariable(rhs.op) && getVariable(rhs.op).type == VarType::VAR_INTEGER &&
                       !(rhs.op == dest.op && lhs.op != dest.op)) {
                auto src = x64_reg_vars.find(rhs.op);
                right = src == x64_reg_vars.end() ? x64_memory(rhs) : src->second;
            } else {
                x64_generateLoadVar(out, VarType::VAR_INTEGER, "%rcx", rhs);
                right = "%rcx";
            }
            x64_generateLoadVar(out, VarType::VAR_INTEGER, reg, lhs);
            out << "\t" << op << "q " << right << ", " << reg << "\n";
            x64_emitStoreVar(out, reg, dest);
        };

        if (i.op3.op.empty()) {
            if (!isVariable(i.op1.op))
                throw mx::Exception("arth first must be variable");
            Variable &v = getVariable(i.op1.op);
            if (v.type == VarType::VAR_INTEGER || v.type == VarType::VAR_POINTER) {
                emitIntegerOp(i.op1, i.op2, i.op1);
            } else if (v.type == VarType::VAR_FLOAT) {
                x64_generateLoadVar(out, VarType::VAR_FLOAT, "%xmm0", i.op1);
                if (!isVariable(i.op2.op))
                    out << "\t" << arth << "sd " << x64_floatLiteral(i.op2) << "(%rip), %xmm0\n";
                else if (getVariable(i.op2.op).type == VarType::VAR_FLOAT)
                    out << "\t" << arth << "sd " << x64_memory(i.op2) << ", %xmm0\n";
                else {
                    x64_generateLoadVar(out, VarType::VAR_FLOAT, "%xmm1", i.op2);
                    out << "\t" << arth << "sd %xmm1, %xmm0\n";
                }
                out << "\tmovsd %xmm0, " << x64_memory(i.op1) << "\n";
            } else
                throw mx::Exception("arth unsupported type");
        } else {
            if (!isVariable(i.op1.op))
                throw mx::Exception("arth first must be variable");
            Variable &v = getVariable(i.op1.op);
            if (v.type == VarType::VAR_INTEGER || v.type == VarType::VAR_POINTER) {
                emitIntegerOp(i.op2, i.op3, i.op1);
            } else if (v.type == VarType::VAR_FLOAT) {
                x64_generateLoadVar(out, VarType::VAR_FLOAT, "%xmm0", i.op2);
                if (!isVariable(i.op3.op))
                    out << "\t" << arth << "sd " << x64_floatLiteral(i.op3) << "(%rip), %xmm0\n";
                else if (getVariable(i.op3.op).type == VarType::VAR_FLOAT)
                    out << "\t" << arth << "sd " << x64_memory(i.op3) << ", %xmm0\n";
                else {
                    x64_generateLoadVar(out, VarType::VAR_FLOAT, "%xmm1", i.op3);
                    out << "\t" << arth << "sd %xmm1, %xmm0\n";
                }
                out << "\tmovsd %xmm0, " << x64_memory(i.op1) << "\n";
            } else
                throw mx::Exception("arth unsupported type");
        }
    }

    void Program::x64_gen_exit(std::ostream &out, const Instruction &i) {

        bool uses_std_module = false;
        for (const auto &e : external) {
            if (e.mod == "std") {
                uses_std_module = true;
                break;
            }
        }

        if (uses_std_module) {
            out << "\t# Clean up program arguments before exit\n";
            size_t total = x64_reserve_call_area(out, 0);
            out << "\tcall free_program_args\n";
            x64_release_call_area(out, total);
        }

        if (!i.op1.op.empty()) {
            std::vector<Operand> opz;
            opz.push_back(i.op1);
            x64_generateFunctionCall(out, "exit", opz);
        } else
            throw mx::Exception("exit requires argument");
    }

    void Program::x64_gen_fcmp(std::ostream &out, const Instruction &i) {
        if (i.op2.op.empty()) {
            throw mx::Exception("FCMP requires two operands");
        }

        x64_generateLoadVar(out, VarType::VAR_FLOAT, "%xmm0", i.op1);
        x64_generateLoadVar(out, VarType::VAR_FLOAT, "%xmm1", i.op2);
        out << "\tcomisd %xmm1, %xmm0\n";
        last_cmp_type = CMP_FLOAT;
    }

    void Program::x64_gen_jae(std::ostream &out, const Instruction &i) {
        out << "\tjae ." << i.op1.op << "\n";
    }

    void Program::x64_gen_jbe(std::ostream &out, const Instruction &i) {
        out << "\tjbe ." << i.op1.op << "\n";
    }

    void Program::x64_gen_jc(std::ostream &out, const Instruction &i) {
        out << "\tjc ." << i.op1.op << "\n";
    }

    void Program::x64_gen_jnc(std::ostream &out, const Instruction &i) {
        out << "\tjnc ." << i.op1.op << "\n";
    }

    void Program::x64_gen_jp(std::ostream &out, const Instruction &i) {
        out << "\tjp ." << i.op1.op << "\n";
    }

    void Program::x64_gen_jnp(std::ostream &out, const Instruction &i) {
        out << "\tjnp ." << i.op1.op << "\n";
    }

    void Program::x64_gen_jo(std::ostream &out, const Instruction &i) {
        out << "\tjo ." << i.op1.op << "\n";
    }

    void Program::x64_gen_jno(std::ostream &out, const Instruction &i) {
        out << "\tjno ." << i.op1.op << "\n";
    }

    void Program::x64_gen_js(std::ostream &out, const Instruction &i) {
        out << "\tjs ." << i.op1.op << "\n";
    }

    void Program::x64_gen_jns(std::ostream &out, const Instruction &i) {
        out << "\tjns ." << i.op1.op << "\n";
    }
} // namespace mxvm
