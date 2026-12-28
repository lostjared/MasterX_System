/**
 * @file icode_gen.cpp
 * @brief x86-64 System V ABI native code generator for Linux/macOS
 * @author Jared Bruni
 */
#include "mxvm/icode.hpp"
#include "graphics_native_signature.hpp"
#include "native_registers.hpp"
#include "native_string_print.hpp"

#include <algorithm>
#include <charconv>
#include <set>
#include <span>
#include <unordered_set>

namespace mxvm {

    static int error_label_count = 0;

    using native::RealType;

    std::string Program::getPlatformSymbolName(const std::string &name) {
        if (platform == Platform::DARWIN) {
            if (!name.empty() && name[0] != '_')
                return "_" + name;
            else
                return name;
        }
        return name;
    }

    // 64-bit x86 arithmetic and comparisons sign-extend a 32-bit immediate.
    static bool sysv_immediate(const std::string &literal) {
        if (literal.empty())
            return false;
        int32_t value;
        const auto end = literal.data() + literal.size();
        const auto parsed = std::from_chars(literal.data(), end, value);
        return parsed.ec == std::errc{} && parsed.ptr == end;
    }

    void Program::sysv_analyzeRegAlloc(bool uses_std_module, size_t begin, size_t end) {
        sysv_reg_vars.clear();
        sysv_reg_save_order.clear();

        // Numeric leaf bodies never use the argument registers for calls,
        // conversions or indexed memory operations. Keep r10/r11 as scratch.
        bool numeric_leaf = true;
        bool single_main = !object && begin == 0 && end == inc.size() && objects.empty();
        const native::IntegerFlow flow(*this, begin == 0);
        sysv_private_main = flow.available();
        const auto weights = native::register_weights(*this, begin, end);
        std::unordered_map<std::string, size_t> usage_count;
        std::unordered_set<std::string> uncached;
        auto check_alias = [&](const Operand &op, bool address_taken = false) {
            if (!op.op.empty() && (address_taken || op.op.find('.') != std::string::npos ||
                                   !op.object.empty()) && isVariable(op.op))
                uncached.insert(getMangledName(op));
        };
        for (size_t index = begin; index < end; ++index) {
            const auto &ins = inc[index];
            if (ins.instruction == CALL)
                single_main = false;
            check_alias(ins.op1);
            check_alias(ins.op2, ins.instruction == LEA);
            check_alias(ins.op3);
            for (const auto &arg : ins.vop)
                check_alias(arg);
        }
        std::string function_prefix;
        for (const auto &[label, position] : labels)
            if (position.second && position.first == begin)
                function_prefix = label.substr(label.find('_') + 1) + "_";
        auto countOp = [&](const Operand &op, size_t weight) {
            if (!op.op.empty() && isVariable(op.op)) {
                Variable &v = getVariable(op.op);
                if (v.type == VarType::VAR_STRING)
                    numeric_leaf = false;
                if (v.type == VarType::VAR_INTEGER && !v.is_global && op.op != "rax" &&
                    (flow.tracked(op.op) || (single_main && function_prefix.empty()) ||
                     (!function_prefix.empty() && op.op.starts_with(function_prefix))) &&
                    !uncached.contains(getMangledName(op)) &&
                    op.op.find('.') == std::string::npos &&
                    op.op.find("_tmpptr") == std::string::npos) {
                    usage_count[op.op] += weight;
                }
            }
        };

        for (size_t index = begin; index < end; ++index) {
            const auto &instr = inc[index];
            const auto op = instr.instruction;
            if (!((op >= ADD && op <= JB) || (op >= JAE && op <= JNS) ||
                  op == MOV || op == NEG || op == RET || op == DONE))
                numeric_leaf = false;
            if (op == PUSH || op == POP)
                continue;
            const auto weight = weights[index - begin];
            countOp(instr.op1, weight);
            countOp(instr.op2, weight);
            countOp(instr.op3, weight);
            for (const auto &vop : instr.vop)
                countOp(vop, weight);
        }

        std::vector<std::pair<std::string, size_t>> sorted_vars(usage_count.begin(), usage_count.end());
        // Keep allocation stable when variables have equal frequency.  This
        // makes generated assembly reproducible across compiler invocations.
        std::sort(sorted_vars.begin(), sorted_vars.end(),
                  [](const auto &a, const auto &b) {
                      if (a.second != b.second)
                          return a.second > b.second;
                      return a.first < b.first;
                  });

        std::vector<std::string> available_regs;
        if (numeric_leaf)
            available_regs = {"%r8", "%r9", "%rsi", "%rdi"};
        // r8/r9 are free during setup of calls with at most four arguments.
        // r10/r11 are scratch, and rbx holds the stack across aligned calls.
        if (!numeric_leaf && flow.narrow_calls())
            available_regs = {"%r8", "%r9"};
        std::vector<std::string> saved = {"%r14", "%r15"};
        if (!uses_std_module || numeric_leaf)
            saved.insert(saved.end(), {"%r12", "%r13"});
        flow.allocate(*this, sorted_vars, available_regs, saved, 2,
                      sysv_reg_vars, sysv_reg_save_order, numeric_leaf);
    }

    void Program::sysv_emitFlushRegs(std::ostream &out) {
        for (const auto &[var, reg] : sysv_reg_vars) {
            out << "\tmovq " << reg << ", " << getPlatformSymbolName(getMangledName(var)) << "(%rip)\n";
        }
    }

    static void sysv_reload(Program &program, std::ostream &out, bool initial_load,
                            std::span<const Instruction> entry = {}) {
        const native::IntegerFlow flow(program, initial_load);
        for (const auto &[var, reg] : program.sysv_reg_vars) {
            if (!flow.live_on_entry(var)) continue;
            // A leading assignment supplies the initial value unless an earlier
            // move reads it. Never look past a branch, call or indirect access.
            bool overwritten = false;
            for (const auto &ins : entry) {
                if (ins.instruction != MOV || ins.op2.op == var)
                    break;
                if (ins.op1.op == var) {
                    overwritten = true;
                    break;
                }
            }
            if (overwritten)
                continue;
            if (initial_load)
                out << "\tmovq $" << program.getVariable(var).var_value.int_value << ", " << reg << "\n";
            else
                out << "\tmovq " << program.getPlatformSymbolName(program.getMangledName(var)) << "(%rip), " << reg << "\n";
        }
    }

    void Program::sysv_emitReloadRegs(std::ostream &out, bool initial_load) {
        sysv_reload(*this, out, initial_load);
    }

    void Program::sysv_emitSaveRegs(std::ostream &out) {
        for (const auto &reg : sysv_reg_save_order) {
            out << "\tpushq " << reg << "\n";
        }
    }

    void Program::sysv_emitRestoreRegs(std::ostream &out) {
        for (auto it = sysv_reg_save_order.rbegin(); it != sysv_reg_save_order.rend(); ++it) {
            out << "\tpopq " << *it << "\n";
        }
    }

    void Program::sysv_emitStoreVar(std::ostream &out, const std::string &srcReg, const Operand &dest) {
        auto it = sysv_reg_vars.find(dest.op);
        if (it != sysv_reg_vars.end()) {
            if (srcReg != it->second)
                out << "\tmovq " << srcReg << ", " << it->second << "\n";
        } else {
            out << "\tmovq " << srcReg << ", " << getPlatformSymbolName(getMangledName(dest)) << "(%rip)\n";
        }
    }

    void Program::sysv_emitStoreVarImm(std::ostream &out, const std::string &imm, const Operand &dest) {
        auto it = sysv_reg_vars.find(dest.op);
        if (it != sysv_reg_vars.end()) {
            out << "\tmovq $" << imm << ", " << it->second << "\n";
        } else if (sysv_immediate(imm)) {
            out << "\tmovq $" << imm << ", " << getPlatformSymbolName(getMangledName(dest)) << "(%rip)\n";
        } else {
            out << "\tmovq $" << imm << ", %rax\n";
            sysv_emitStoreVar(out, "%rax", dest);
        }
    }

    void Program::sysv_emitLoadVar(std::ostream &out, const std::string &dstReg, const Operand &src) {
        auto it = sysv_reg_vars.find(src.op);
        if (it != sysv_reg_vars.end()) {
            if (dstReg != it->second)
                out << "\tmovq " << it->second << ", " << dstReg << "\n";
        } else {
            out << "\tmovq " << getPlatformSymbolName(getMangledName(src)) << "(%rip), " << dstReg << "\n";
        }
    }

    void Program::sysv_emitAlignedCall(std::ostream &out, const std::string &symbol) {
        out << "\tmovq %rsp, %rbx\n";
        out << "\tandq $-16, %rsp\n";
        out << "\tcall " << getPlatformSymbolName(symbol) << "\n";
        out << "\tmovq %rbx, %rsp\n";
    }

    void Program::generateCode(const Platform &platform, bool obj, std::ostream &out) {

        native::ScopedIntegerLowering lowering(*this);
        if (arm64_target) {
            arm64_generateCode(platform, obj, out);
            return;
        }

        if (platform == Platform::WINX64) {
            x64_generateCode(platform, obj, out);
            return;
        }

        this->add_standard();
        std::unordered_map<int, std::string> labels_;
        for (auto &l : labels) {
            labels_[l.second.first] = l.first;
        }

        bool uses_std_module = false;
        for (const auto &e : external) {
            if (e.mod == "std") {
                uses_std_module = true;
                break;
            }
        }

        if (platform == Platform::DARWIN)
            out << ".section __DATA, __data\n";
        else
            out << ".section .data\n";

        std::vector<std::string> var_names;
        for (auto &v : vars) {
            var_names.push_back(v.first);
        }
        std::sort(var_names.begin(), var_names.end());

        auto exported = [&](const std::string &v) {
            if (!object || v.find("_tmpptr") != std::string::npos) return false;
            const std::string local_name = v.starts_with(name + ".") ? v.substr(name.size() + 1) : v;
            for (const auto &[label, position] : labels)
                if (position.second && local_name.starts_with(label.substr(label.find('_') + 1) + "_"))
                    return false;
            return true; // Unit storage and transfer slots without a function prefix are shared.
        };
        for (auto &v : var_names) {
            const std::string var_out_name = getPlatformSymbolName(getMangledName(v));
            auto varx = getVariable(v);
            if (varx.type == VarType::VAR_INTEGER) {
                if (exported(v)) out << "\t.global " << var_out_name << "\n";
                out << "\t.balign 8\n";
                out << "\t" << var_out_name << ": .quad " << vars[v].var_value.int_value << "\n";
                continue;
            }
            if (varx.type == VarType::VAR_FLOAT) {
                if (exported(v)) out << "\t.global " << var_out_name << "\n";
                out << "\t.balign 8\n";
                out << "\t" << var_out_name << ": .double " << vars[v].var_value.float_value << "\n";
                continue;
            }
            if (varx.type == VarType::VAR_BYTE) {
                if (exported(v)) out << "\t.global " << var_out_name << "\n";
                out << "\t" << var_out_name << ": .byte " << vars[v].var_value.int_value << "\n";
            }
        }
        if (platform == Platform::DARWIN)
            out << ".section __TEXT,__cstring\n";
        else
            out << ".section .rodata\n";

        for (auto &v : var_names) {
            auto varx = getVariable(v);
            if (varx.type == VarType::VAR_STRING && varx.var_value.buffer_size == 0) {
                const std::string var_out_name = getPlatformSymbolName(getMangledName(v));
                out << "\t" << var_out_name << ": .asciz " << "\"" << escapeNewLines(vars[v].var_value.str_value) << "\"\n";
                continue;
            }
        }

        if (platform == Platform::DARWIN)
            out << ".section __DATA,__bss\n";
        else
            out << ".section .bss\n";

        for (auto &v : var_names) {
            const std::string var_out_name = getPlatformSymbolName(getMangledName(v));
            auto varx = getVariable(v);
            if (varx.type == VarType::VAR_POINTER) {
                if (exported(v)) out << "\t.global " << var_out_name << "\n";
                out << "\t.balign 8\n\t" << var_out_name << ": .zero 8\n";
            } else if (varx.type == VarType::VAR_STRING && varx.var_value.buffer_size > 0) {
                if (exported(v)) out << "\t.global " << var_out_name << "\n";
                out << "\t.balign 8\n\t" << var_out_name << ": .zero " << varx.var_value.buffer_size << "\n";
            }
        }
        if (platform == Platform::DARWIN)
            out << ".section __TEXT, __text\n";
        else
            out << ".section .text\n";

        for (auto &lbl : labels) {
            if (lbl.second.second == true) {
                out << "\t.global " << getPlatformSymbolName(name + "_" + lbl.first) << "\n";
            }
        }
        std::sort(external.begin(), external.end(), [](const ExternalFunction &a, const ExternalFunction &b) {
            if (a.mod == b.mod)
                return a.name < b.name;
            return a.mod < b.mod;
        });

        std::set<std::string> externs;
        for (const auto &e : external) {
            if (!e.module) continue; // Object symbols are collected from referenced operands below.
            std::string symbol = e.name;
            std::replace(symbol.begin(), symbol.end(), '.', '_');
            if (symbol != "stdin" && symbol != "stdout" && symbol != "stderr")
                externs.insert(getPlatformSymbolName(symbol));
        }
        if (base && std::any_of(base->external.begin(), base->external.end(),
                                [](const ExternalFunction &e) { return e.mod == "std"; }))
            externs.insert(getPlatformSymbolName("free_program_args"));
        auto collect = [&](const Operand &operand) {
            if (operand.op.empty()) return;
            if (operand.op == "stdin" || operand.op == "stdout" || operand.op == "stderr" ||
                operand.op == name + ".stdin" || operand.op == name + ".stdout" ||
                operand.op == name + ".stderr") {
                std::string stream = operand.op.substr(operand.op.find_last_of('.') == std::string::npos ? 0 : operand.op.find_last_of('.') + 1);
                externs.insert(getPlatformSymbolName(stream));
                return;
            }
            if ((!operand.object.empty() && operand.object != name) ||
                (operand.op.find('.') != std::string::npos && operand.op.substr(0, operand.op.find('.')) != name))
                externs.insert(getPlatformSymbolName(getMangledName(operand)));
        };
        for (const auto &instruction : inc) {
            if (instruction.instruction == GETLINE)
                externs.insert(getPlatformSymbolName("stdin"));
            collect(instruction.op1); collect(instruction.op2); collect(instruction.op3);
            for (const auto &operand : instruction.vop) collect(operand);
        }
        for (const auto &symbol : externs) out << "\t.extern " << symbol << "\n";

        auto nextFunction = [&](size_t start) {
            size_t end = inc.size();
            for (const auto &[label, position] : labels)
                if (position.second && position.first > start)
                    end = std::min(end, static_cast<size_t>(position.first));
            return end;
        };
        std::unordered_map<std::string, std::pair<size_t, size_t>> save_counts;
        std::unordered_set<std::string> used_elsewhere;
        for (const auto &instruction : inc) {
            auto visit = [&](const Operand &operand) {
                if (operand.op.empty() || !isVariable(operand.op)) return;
                if ((instruction.instruction == PUSH || instruction.instruction == POP) &&
                    &operand == &instruction.op1)
                    ++(instruction.instruction == PUSH ? save_counts[operand.op].first : save_counts[operand.op].second);
                else
                    used_elsewhere.insert(operand.op);
            };
            visit(instruction.op1); visit(instruction.op2); visit(instruction.op3);
            for (const auto &operand : instruction.vop) visit(operand);
        }
        std::unordered_set<std::string> unused_saves;
        for (const auto &[var, counts] : save_counts)
            if (var.ends_with("_result") && counts.first == counts.second &&
                !used_elsewhere.contains(var))
                unused_saves.insert(var);
        const auto main_end = nextFunction(0);
        sysv_analyzeRegAlloc(uses_std_module, 0, main_end);

        if (!this->object) {
            out << "\t.p2align 4, 0x90\n";
            out << ".global " << getPlatformSymbolName("main") << "\n";
            out << getPlatformSymbolName("main") << ":\n";
            out << "\tpush %rbp\n";
            out << "\tmov %rsp, %rbp\n";
            out << "\tpush %rbx\n";
            if (uses_std_module) {
                out << "\tsub $8, %rsp\n";
                out << "\tmovq %rsp, %rbx\n";
                out << "\tandq $-16, %rsp\n";
                out << "\tcall " << getPlatformSymbolName("set_program_args") << "\n";
                out << "\tmovq %rbx, %rsp\n";
            } else {
                out << "\tsub $8, %rsp\n";
            }
            sysv_emitSaveRegs(out);
            sysv_reload(*this, out, true, std::span(inc).first(main_end));
        }

        bool done_found = false;

        for (size_t i = 0; i < inc.size(); ++i) {
            const Instruction &instr = inc[i];
            for (auto l : labels) {
                if (l.second.first == i && l.second.second) {
                    const auto end = nextFunction(i);
                    sysv_analyzeRegAlloc(uses_std_module, i, end);
                    out << "\t.p2align 4, 0x90\n";
                    out << getPlatformSymbolName(name + "_" + l.first) << ":\n";
                    out << "\tpush %rbp\n";
                    out << "\tmov %rsp, %rbp\n";
                    out << "\tpush %rbx\n";
                    out << "\tsub $8, %rsp\n";
                    sysv_emitSaveRegs(out);
                    sysv_reload(*this, out, false, std::span(inc).subspan(i, end - i));
                    if (isVariable("rax") && getVariable("rax").type == VarType::VAR_INTEGER) {
                        Operand rax_op;
                        rax_op.op = "rax";
                        sysv_emitStoreVar(out, "%rax", rax_op);
                    }
                    break;
                }
            }
            for (auto l : labels) {
                if (l.second.first == i && !l.second.second) {
                    out << "." << l.first << ":\n";
                }
            }
            if (instr.instruction == DONE)
                done_found = true;
            if ((instr.instruction == PUSH || instr.instruction == POP) &&
                unused_saves.contains(instr.op1.op))
                continue;
            generateInstruction(out, instr);
        }

#ifndef __EMSCRIPTEN__
        if (this->object == false && done_found == false)
            throw mx::Exception("Program missing done to signal completion.\n");
#endif
        if (platform == Platform::LINUX)
            out << "\n\n\n.section .note.GNU-stack,\"\",@progbits\n\n";

        std::string mainFunc = " Object";
        if (root_name == name)
            mainFunc = " Program";
        std::cout << Col("MXVM: Compiled: ", mx::Color::BRIGHT_BLUE) << name << ".s" << mainFunc << Col(" platform: ", mx::Color::BRIGHT_CYAN) << ((platform == Platform::LINUX) ? "Linux" : "macOS") << "\n";
    }

    void Program::generateInstruction(std::ostream &out, const Instruction &i) {
        if (i.instruction < JMP || i.instruction > JNS) {
            last_cmp_type = CMP_NONE;
        }
        switch (i.instruction) {
        case ADD:
            gen_arth(out, "add", i);
            break;
        case SUB:
            gen_arth(out, "sub", i);
            break;
        case MUL:
            gen_arth(out, "mul", i);
            break;
        case STRING_PRINT: {
            auto args = native::string_print_args(*this, i);
            generateFunctionCall(out, "snprintf", args);
            break;
        }
        case PRINT:
            gen_print(out, i);
            break;
        case EXIT:
            gen_exit(out, i);
            break;
        case MOV:
            gen_mov(out, i);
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
            gen_jmp(out, i);
            break;
        case CMP:
            gen_cmp(out, i);
            break;
        case ALLOC:
            gen_alloc(out, i);
            break;
        case FREE:
            gen_free(out, i);
            break;
        case REALLOC:
            gen_realloc(out, i);
            break;
        case LOAD:
            gen_load(out, i);
            break;
        case STORE:
            gen_store(out, i);
            break;
        case RET:
            gen_ret(out, i);
            break;
        case CALL:
            gen_call(out, i);
            break;
        case DONE:
            gen_done(out, i);
            break;
        case AND:
            gen_bitop(out, "and", i);
            break;
        case OR:
            gen_bitop(out, "or", i);
            break;
        case XOR:
            gen_bitop(out, "xor", i);
            break;
        case NOT:
            gen_not(out, i);
            break;
        case DIV:
            gen_div(out, i);
            break;
        case MOD:
            gen_mod(out, i);
            break;
        case PUSH:
            gen_push(out, i);
            break;
        case POP:
            gen_pop(out, i);
            break;
        case STACK_LOAD:
            gen_stack_load(out, i);
            break;
        case STACK_STORE:
            gen_stack_store(out, i);
            break;
        case STACK_SUB:
            gen_stack_sub(out, i);
            break;
        case GETLINE:
            gen_getline(out, i);
            break;
        case TO_INT:
            gen_to_int(out, i);
            break;
        case TO_FLOAT:
            gen_to_float(out, i);
            break;
        case INVOKE:
            gen_invoke(out, i);
            break;
        case RETURN:
            gen_return(out, i);
            break;
        case NEG:
            gen_neg(out, i);
            break;
        case FCMP:
            gen_fcmp(out, i);
            break;
        case JAE:
            gen_jae(out, i);
            break;
        case JBE:
            gen_jbe(out, i);
            break;
        case JC:
            gen_jc(out, i);
            break;
        case JNC:
            gen_jnc(out, i);
            break;
        case JP:
            gen_jp(out, i);
            break;
        case JNP:
            gen_jnp(out, i);
            break;
        case JO:
            gen_jo(out, i);
            break;
        case JNO:
            gen_jno(out, i);
            break;
        case JS:
            gen_js(out, i);
            break;
        case JNS:
            gen_jns(out, i);
            break;
        case LEA:
            gen_lea(out, i);
            break;
        default:
            throw mx::Exception("Invalid or unsupported instruction: " + std::to_string(static_cast<unsigned int>(i.instruction)));
        }
    }
    void Program::gen_done(std::ostream &out, const Instruction &i) {
        bool uses_std_module = false;
        for (const auto &e : external) {
            if (e.mod == "std") {
                uses_std_module = true;
                break;
            }
        }

        // Private main slots have no observer after DONE.
        if (!sysv_private_main)
            sysv_emitFlushRegs(out);
        if (uses_std_module && !this->object) {
            out << "\tmovq %rsp, %rbx\n";
            out << "\tandq $-16, %rsp\n";
            out << "\tcall " << getPlatformSymbolName("free_program_args") << "\n";
            out << "\tmovq %rbx, %rsp\n";
        }

        out << "\txor %eax, %eax\n";
        sysv_emitRestoreRegs(out);
        out << "\tmovq -8(%rbp), %rbx\n";
        out << "\tleave\n";
        out << "\tret\n";
    }

    void Program::gen_ret(std::ostream &out, const Instruction &i) {
        sysv_emitFlushRegs(out);
        if (isVariable("rax") && getVariable("rax").type == VarType::VAR_INTEGER) {
            Operand rax_op;
            rax_op.op = "rax";
            sysv_emitLoadVar(out, "%rax", rax_op);
        }
        sysv_emitRestoreRegs(out);
        out << "\tmovq -8(%rbp), %rbx\n";
        out << "\tleave\n";
        out << "\tret\n";
    }

    void Program::gen_return(std::ostream &out, const Instruction &i) {
        if (isVariable(i.op1.op)) {
            Variable &v = getVariable(i.op1.op);
            if (this->last_call_returns_owned_ptr) {
                v.var_value.owns = true;
            }
            switch (v.type) {
            case VarType::VAR_FLOAT:
                out << "\tmovsd %xmm0, " << getMangledName(i.op1) << "(%rip)\n";
                break;
            default:
                sysv_emitStoreVar(out, "%rax", i.op1);
            }

        } else {
            throw mx::Exception("return: " + i.op1.op + " requires variable\n");
        }
    }

    void Program::gen_neg(std::ostream &out, const Instruction &i) {
        if (isVariable(i.op1.op)) {
            Variable &v = getVariable(i.op1.op);
            if (v.type == VarType::VAR_INTEGER) {
                generateLoadVar(out, v.type, "%rcx", i.op1);
                out << "\tnegq %rcx\n";
                sysv_emitStoreVar(out, "%rcx", i.op1);
            } else if (v.type == VarType::VAR_FLOAT) {
                generateLoadVar(out, VarType::VAR_FLOAT, "%xmm0", i.op1);
                out << "\txorpd %xmm1, %xmm1\n";
                out << "\tsubsd %xmm0, %xmm1\n";
                out << "\tmovsd %xmm1, " << getMangledName(i.op1) << "(%rip)\n";
            } else {
                throw mx::Exception("neg requires float or integer.");
            }
        } else {
            throw mx::Exception("neg requires variable");
        }
    }

    void Program::gen_lea(std::ostream &out, const Instruction &i) {
        if (!isVariable(i.op1.op))
            throw mx::Exception("LEA destination must be a variable");
        if (!isVariable(i.op2.op))
            throw mx::Exception("LEA source must be a variable");

        // Flush source register to memory before taking its address
        auto it = sysv_reg_vars.find(i.op2.op);
        if (it != sysv_reg_vars.end()) {
            out << "\tmovq " << it->second << ", " << getPlatformSymbolName(getMangledName(i.op2)) << "(%rip)\n";
        }

        out << "\tleaq " << getPlatformSymbolName(getMangledName(i.op2)) << "(%rip), %rax\n";
        sysv_emitStoreVar(out, "%rax", i.op1);
        getVariable(i.op1.op).var_value.owns = false;
    }

    void Program::gen_invoke(std::ostream &out, const Instruction &i) {
        if (i.op1.op.empty()) {
            throw mx::Exception("invoke instruction requires operand of instruction name");
        }
        std::vector<Operand> op;
        op.push_back(i.op1);
        if (!i.op2.op.empty())
            op.push_back(i.op2);
        if (!i.op3.op.empty())
            op.push_back(i.op3);
        for (const auto &vx : i.vop) {
            if (!vx.op.empty())
                op.push_back(vx);
        }
        generateInvokeCall(out, op);
    }

    void Program::generateInvokeCall(std::ostream &out, std::vector<Operand> &op) {
        if (op.empty() || op[0].op.empty()) {
            throw mx::Exception("invoke instruction requires operand of instruction name");
        }
        std::string name = op[0].op;
        std::vector<Operand> args;
        for (size_t i = 1; i < op.size(); ++i) {
            if (!op[i].op.empty())
                args.push_back(op[i]);
        }

        if (isFunctionReturningOwnedPtr(name)) {
            this->last_call_returns_owned_ptr = true;
        } else {
            this->last_call_returns_owned_ptr = false;
        }
        generateFunctionCall(out, name, args);
    }

    void Program::generateFunctionCall(std::ostream &out, const std::string &name, std::vector<Operand> &op) {
        const std::vector<Operand> &args = op;
        xmm_offset = 0;
        const auto *graphics = native::find_graphics_signature(name);

        out << "\tmovq %rsp, %rbx\n";
        out << "\tandq $-16, %rsp\n";

        // System V assigns integer and floating-point arguments from separate
        // register sequences.  The old shared counter stopped after six total
        // arguments, so calls such as mxvk_camera(float x, ..., float far)
        // silently omitted the final XMM arguments and used uninitialised
        // values.  Classify every argument first, then spill only arguments
        // which exceed their own register class.
        struct SysVArgument {
            Operand operand;
            VarType type;
            RealType real;
            int register_index;
            size_t stack_index;
        };
        std::vector<SysVArgument> locations;
        size_t stack_count = 0;
        int integer_register = 0;
        int float_register = 0;
        for (size_t argument_index = 0; argument_index < args.size(); ++argument_index) {
            const auto &arg = args[argument_index];
            VarType type = isVariable(arg.op) ? getVariable(arg.op).type : VarType::VAR_INTEGER;
            RealType real = type == VarType::VAR_FLOAT ? RealType::double_precision : RealType::none;
            if (graphics && argument_index < graphics->parameters.size())
                real = graphics->parameters[argument_index].real;
            int register_index = -1;
            if (real != RealType::none) {
                if (float_register < 8)
                    register_index = float_register++;
            } else {
                if (type == VarType::VAR_FLOAT)
                    type = VarType::VAR_INTEGER;
                if (integer_register < 6)
                    register_index = integer_register++;
            }
            const size_t stack_index = register_index < 0 ? stack_count++ : 0;
            locations.push_back({arg, type, real, register_index, stack_index});
        }

        if (stack_count != 0) {
            const size_t stack_bytes = stack_count * 8;
            const size_t aligned = (stack_bytes + 15) & ~(size_t)15;
            out << "\tsubq $" << aligned << ", %rsp\n";
        }

        // Spill first: the temporary registers used to materialize stack
        // arguments must not overwrite already prepared register arguments.
        for (const auto &location : locations) {
            if (location.register_index < 0) {
                if (location.real != RealType::none) {
                    generateLoadVar(out, VarType::VAR_FLOAT, "%xmm0", location.operand);
                    if (location.real == RealType::single)
                        out << "\tcvtsd2ss %xmm0, %xmm0\n";
                    out << "\tmov" << (location.real == RealType::single ? "ss" : "sd")
                        << " %xmm0, " << (location.stack_index * 8) << "(%rsp)\n";
                } else {
                    generateLoadVar(out, location.type, "%rax", location.operand);
                    out << "\tmovq %rax, " << (location.stack_index * 8) << "(%rsp)\n";
                }
            }
        }

        for (const auto &location : locations) {
            if (location.register_index >= 0) {
                if (location.real != RealType::none) {
                    generateLoadVar(out, VarType::VAR_FLOAT,
                                    "%xmm" + std::to_string(location.register_index),
                                    location.operand);
                    if (location.real == RealType::single)
                        out << "\tcvtsd2ss %xmm" << location.register_index << ", %xmm"
                            << location.register_index << "\n";
                } else
                    generateLoadVar(out, location.type,
                                    getRegisterByIndex(location.register_index, location.type),
                                    location.operand);
            }
        }

        // SysV variadic functions inspect AL to find the vector arguments.
        if (float_register)
            out << "\tmovl $" << float_register << ", %eax\n";
        else
            out << "\txor %eax, %eax\n";
        out << "\tcall " << getPlatformSymbolName(name == "abs" ? "llabs" : name) << "\n";
        if (graphics && graphics->float_result)
            out << "\tcvtss2sd %xmm0, %xmm0\n";
        // A C int result in EAX needs sign extension to an MXVM integer.
        static const std::unordered_set<std::string> int_results = {
            "argc", "atoi", "rand", "strcmp", "strncmp", "strcoll", "memcmp", "system",
            "isalpha", "isdigit", "isspace", "tolower", "toupper", "snprintf",
            "printf", "putchar", "getchar", "fgetc", "fputc", "fputs", "puts",
            "fflush", "fclose", "feof", "ferror", "fseek", "remove", "rename", "setvbuf",
            "scanf", "fscanf", "sscanf", "fprintf", "sprintf", "ungetc", "getc"
        };
        if ((graphics && graphics->int_result) || int_results.contains(name))
            out << "\tcltq\n";
        out << "\tmovq %rbx, %rsp\n";
    }

    void Program::gen_call(std::ostream &out, const Instruction &i) {
        if (isFunctionValid(i.op1.op)) {
            if (!sysv_private_main) sysv_emitFlushRegs(out);
            if (isVariable("rax") && getVariable("rax").type == VarType::VAR_INTEGER) {
                Operand rax_op;
                rax_op.op = "rax";
                sysv_emitLoadVar(out, "%rax", rax_op);
            }
            out << "\tmovq %rsp, %rbx\n";
            out << "\tandq $-16, %rsp\n";
            out << "\tcall " << getPlatformSymbolName(getMangledName(i.op1)) << "\n";
            out << "\tmovq %rbx, %rsp\n";
            if (i.op1.op.find("FUNC_") != std::string::npos &&
                isVariable("rax") && getVariable("rax").type == VarType::VAR_INTEGER) {
                Operand rax_op;
                rax_op.op = "rax";
                out << "\tmovq %rax, " << getMangledName(rax_op) << "(%rip)\n";
            }
            if (!sysv_private_main) sysv_emitReloadRegs(out);
        } else {
            throw mx::Exception("Function " + i.op1.op + " not found!");
        }
    }

    void Program::gen_alloc(std::ostream &out, const Instruction &i) {
        if (!isVariable(i.op1.op)) {
            throw mx::Exception("ALLOC destination must be a variable");
        }

        Variable &v = getVariable(i.op1.op);
        if (v.type != VarType::VAR_POINTER) {
            throw mx::Exception("ALLOC destination must be a pointer\n");
        }

        // A mixed literal/allocated string return has no ownership bit at the
        // call site. Keep its allocated fallback in a reusable function slot.
        std::string return_slot;
        for (const auto &instruction : inc)
            if (instruction.instruction == MOV && instruction.op2.op == i.op1.op &&
                instruction.op1.op.starts_with("__funcret_"))
                return_slot = instruction.op1.op;
        bool mixed_return = false;
        if (!return_slot.empty())
            for (const auto &instruction : inc)
                if (instruction.instruction == MOV && instruction.op1.op == return_slot &&
                    isVariable(instruction.op2.op) &&
                    getVariable(instruction.op2.op).type == VarType::VAR_STRING)
                    mixed_return = true;
        if (mixed_return) {
            sysv_emitLoadVar(out, "%rdi", i.op1);
            sysv_emitAlignedCall(out, "free");
            sysv_emitStoreVarImm(out, "0", i.op1);
        }

        if (!i.op2.op.empty()) {
            if (isVariable(i.op2.op)) {
                sysv_emitLoadVar(out, "%rsi", i.op2);
            } else {
                out << "\tmovq $" << i.op2.op << ", %rsi\n";
            }
        } else {
            out << "\tmovq $8, %rsi\n";
        }

        if (!i.op3.op.empty()) {
            if (isVariable(i.op3.op)) {
                sysv_emitLoadVar(out, "%rdi", i.op3);
            } else if (i.op3.type == OperandType::OP_CONSTANT) {
                out << "\tmovq $" << i.op3.op << ", %rdi\n";
            } else {
                throw mx::Exception("ALLOC: invalid count operand " + i.op3.op);
            }
        } else {
            out << "\tmovq $1, %rdi\n";
        }
        sysv_emitAlignedCall(out, "calloc");
        out << "\ttest %rax, %rax\n";
        out << "\tjz .alloc_failed_" << error_label_count << "\n";
        sysv_emitStoreVar(out, "%rax", i.op1);
        out << "\tjmp .alloc_done_" << error_label_count << "\n";
        out << ".alloc_failed_" << error_label_count << ":\n";
        Instruction failure{};
        failure.op1.op = "1";
        gen_exit(out, failure);
        out << ".alloc_done_" << error_label_count << ":\n";
        error_label_count++;
        v.var_value.owns = true;
    }

    /**
     * @brief Generate System V x86-64 native code for REALLOC
     *
     * Computes total = count * elemSize, calls C realloc() with the
     * existing pointer and new size, and stores the result back.
     * Stack is 16-byte aligned around the call.  Registers are
     * flushed/reloaded via sysv_emitFlushRegs / sysv_emitReloadRegs.
     */
    void Program::gen_realloc(std::ostream &out, const Instruction &i) {
        if (!isVariable(i.op1.op)) {
            throw mx::Exception("REALLOC destination must be a variable");
        }
        Variable &v = getVariable(i.op1.op);
        if (v.type != VarType::VAR_POINTER) {
            throw mx::Exception("REALLOC destination must be a pointer");
        }

        sysv_emitFlushRegs(out);

        // Compute new total size = count * elemSize into %rsi
        // %rdi = existing ptr (for realloc)
        sysv_emitLoadVar(out, "%rdi", i.op1);

        if (!i.op3.op.empty()) {
            if (isVariable(i.op3.op)) {
                sysv_emitLoadVar(out, "%rax", i.op3);
            } else {
                out << "\tmovq $" << i.op3.op << ", %rax\n";
            }
        } else {
            out << "\tmovq $1, %rax\n";
        }

        if (!i.op2.op.empty()) {
            if (isVariable(i.op2.op)) {
                sysv_emitLoadVar(out, "%rcx", i.op2);
            } else {
                out << "\tmovq $" << i.op2.op << ", %rcx\n";
            }
        } else {
            out << "\tmovq $8, %rcx\n";
        }

        const int label = error_label_count++;
        out << "\ttestq %rcx, %rcx\n\tjle .realloc_done_" << label << "\n";
        out << "\ttestq %rax, %rax\n\tjs .realloc_done_" << label << "\n";
        out << "\tjz .realloc_zero_" << label << "\n";
        out << "\timulq %rcx, %rax\n\tjo .realloc_done_" << label << "\n";
        out << "\tmovq %rax, %rsi\n";
        sysv_emitAlignedCall(out, "realloc");
        out << "\ttest %rax, %rax\n";
        out << "\tjz .realloc_done_" << label << "\n";
        sysv_emitStoreVar(out, "%rax", i.op1);
        out << "\tjmp .realloc_done_" << label << "\n";
        out << ".realloc_zero_" << label << ":\n";
        sysv_emitAlignedCall(out, "free");
        sysv_emitStoreVarImm(out, "0", i.op1);
        out << ".realloc_done_" << label << ":\n";
        v.var_value.owns = true;
        sysv_emitReloadRegs(out);
    }

    void Program::gen_load(std::ostream &out, const Instruction &i) {
        if (!isVariable(i.op1.op)) {
            throw mx::Exception("LOAD destination: " + i.op1.op + " must be a variable");
        }
        Variable &dest = getVariable(i.op1.op);

        if (!isVariable(i.op2.op)) {
            throw mx::Exception("LOAD source: " + i.op2.op + " must be a pointer variable");
        }
        Variable &ptrVar = getVariable(i.op2.op);

        if (ptrVar.type == VarType::VAR_POINTER) {
            sysv_emitLoadVar(out, "%rax", i.op2);
        } else if (ptrVar.type == VarType::VAR_STRING) {
            out << "\tleaq " << getPlatformSymbolName(getMangledName(i.op2)) << "(%rip), %rax\n";
        } else {
            throw mx::Exception("LOAD source must be a pointer or string buffer: " + i.op2.op);
        }

        if (!i.op3.op.empty()) {
            if (isVariable(i.op3.op)) {
                sysv_emitLoadVar(out, "%rcx", i.op3);
            } else {
                out << "\tmovq $" << i.op3.op << ", %rcx\n";
            }
        } else {
            out << "\txorq %rcx, %rcx\n";
        }

        if (!i.vop.empty() && !i.vop[0].op.empty()) {
            if (isVariable(i.vop[0].op)) {
                sysv_emitLoadVar(out, "%rdx", i.vop[0]);
                out << "\timulq %rdx, %rcx\n";
                out << "\taddq %rcx, %rax\n";

                switch (dest.type) {
                case VarType::VAR_INTEGER:
                case VarType::VAR_POINTER:
                case VarType::VAR_EXTERN:
                    out << "\tmovq (%rax), %rdx\n";
                    sysv_emitStoreVar(out, "%rdx", i.op1);
                    break;
                case VarType::VAR_FLOAT:
                    out << "\tmovsd (%rax), %xmm0\n";
                    out << "\tmovsd %xmm0, " << getMangledName(i.op1) << "(%rip)\n";
                    break;
                case VarType::VAR_BYTE:
                    out << "\tmovzbq (%rax), %rdx\n";
                    out << "\tmovb %dl, " << getMangledName(i.op1) << "(%rip)\n";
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
                        sysv_emitStoreVar(out, "%rdx", i.op1);
                        break;
                    case VarType::VAR_FLOAT:
                        out << "\tmovsd (%rax,%rcx," << stride << "), %xmm0\n";
                        out << "\tmovsd %xmm0, " << getMangledName(i.op1) << "(%rip)\n";
                        break;
                    case VarType::VAR_BYTE:
                        out << "\tmovzbq (%rax,%rcx," << stride << "), %rdx\n";
                        out << "\tmovb %dl, " << getMangledName(i.op1) << "(%rip)\n";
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
                        sysv_emitStoreVar(out, "%rdx", i.op1);
                        break;
                    case VarType::VAR_FLOAT:
                        out << "\tmovsd (%rax), %xmm0\n";
                        out << "\tmovsd %xmm0, " << getMangledName(i.op1) << "(%rip)\n";
                        break;
                    case VarType::VAR_BYTE:
                        out << "\tmovzbq (%rax), %rdx\n";
                        out << "\tmovb %dl, " << getMangledName(i.op1) << "(%rip)\n";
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
                sysv_emitStoreVar(out, "%rdx", i.op1);
                break;
            case VarType::VAR_FLOAT:
                out << "\tmovsd (%rax,%rcx,8), %xmm0\n";
                out << "\tmovsd %xmm0, " << getMangledName(i.op1) << "(%rip)\n";
                break;
            case VarType::VAR_BYTE:
                out << "\tmovzbq (%rax,%rcx,8), %rdx\n";
                out << "\tmovb %dl, " << getMangledName(i.op1) << "(%rip)\n";
                break;
            default:
                throw mx::Exception("LOAD: unsupported destination type");
            }
        }
    }

    void Program::gen_store(std::ostream &out, const Instruction &i) {
        if (!isVariable(i.op2.op)) {
            throw mx::Exception("STORE destination must be a pointer variable: " + i.op2.op);
        }
        Variable &ptrVar = getVariable(i.op2.op);

        if (ptrVar.type == VarType::VAR_POINTER) {
            sysv_emitLoadVar(out, "%rax", i.op2);
        } else if (ptrVar.type == VarType::VAR_STRING && ptrVar.var_value.buffer_size > 0) {
            out << "\tleaq " << getMangledName(i.op2) << "(%rip), %rax\n";
        } else {
            throw mx::Exception("STORE must target pointer or string buffer");
        }

        if (!i.op3.op.empty()) {
            if (isVariable(i.op3.op)) {
                sysv_emitLoadVar(out, "%rcx", i.op3);
            } else {
                out << "\tmovq $" << i.op3.op << ", %rcx\n";
            }
        } else {
            out << "\txorq %rcx, %rcx\n";
        }

        if (isVariable(i.op1.op)) {
            Variable &src = getVariable(i.op1.op);
            switch (src.type) {
            case VarType::VAR_INTEGER:
            case VarType::VAR_POINTER:
            case VarType::VAR_EXTERN:
                sysv_emitLoadVar(out, "%rdx", i.op1);
                break;
            case VarType::VAR_STRING:
                out << "\tleaq " << getMangledName(i.op1) << "(%rip), %rdx\n";
                break;
            case VarType::VAR_BYTE:
                out << "\tmovzbq " << getMangledName(i.op1) << "(%rip), %rdx\n";
                break;
            case VarType::VAR_FLOAT:
                out << "\tmovsd " << getMangledName(i.op1) << "(%rip), %xmm0\n";
                break;
            default:
                throw mx::Exception("STORE: unsupported source type");
            }
        } else {
            out << "\tmovq $" << i.op1.op << ", %rdx\n";
        }

        if (!i.vop.empty() && !i.vop[0].op.empty()) {
            if (isVariable(i.vop[0].op)) {
                sysv_emitLoadVar(out, "%r8", i.vop[0]);
                out << "\timulq %r8, %rcx\n";
                out << "\taddq %rcx, %rax\n";

                if (isVariable(i.op1.op)) {
                    Variable &src = getVariable(i.op1.op);
                    if (src.type == VarType::VAR_FLOAT) {
                        out << "\tmovsd %xmm0, (%rax)\n";
                    } else if (src.type == VarType::VAR_BYTE) {
                        out << "\tmovb %dl, (%rax)\n";
                    } else {
                        out << "\tmovq %rdx, (%rax)\n";
                    }
                } else {
                    out << "\tmovq %rdx, (%rax)\n";
                }
            } else {
                size_t stride = static_cast<size_t>(std::stoll(i.vop[0].op, nullptr, 0));

                if (stride == 1 || stride == 2 || stride == 4 || stride == 8) {
                    if (isVariable(i.op1.op)) {
                        Variable &src = getVariable(i.op1.op);
                        if (src.type == VarType::VAR_FLOAT) {
                            out << "\tmovsd %xmm0, (%rax,%rcx," << stride << ")\n";
                        } else if (src.type == VarType::VAR_BYTE) {
                            out << "\tmovb %dl, (%rax,%rcx," << stride << ")\n";
                        } else {
                            out << "\tmovq %rdx, (%rax,%rcx," << stride << ")\n";
                        }
                    } else {
                        out << "\tmovq %rdx, (%rax,%rcx," << stride << ")\n";
                    }
                } else {
                    out << "\timulq $" << stride << ", %rcx\n";
                    out << "\taddq %rcx, %rax\n";

                    if (isVariable(i.op1.op)) {
                        Variable &src = getVariable(i.op1.op);
                        if (src.type == VarType::VAR_FLOAT) {
                            out << "\tmovsd %xmm0, (%rax)\n";
                        } else if (src.type == VarType::VAR_BYTE) {
                            out << "\tmovb %dl, (%rax)\n";
                        } else {
                            out << "\tmovq %rdx, (%rax)\n";
                        }
                    } else {
                        out << "\tmovq %rdx, (%rax)\n";
                    }
                }
            }
        } else {
            if (isVariable(i.op1.op)) {
                Variable &src = getVariable(i.op1.op);
                if (src.type == VarType::VAR_FLOAT) {
                    out << "\tmovsd %xmm0, (%rax,%rcx,8)\n";
                } else if (src.type == VarType::VAR_BYTE) {
                    out << "\tmovb %dl, (%rax,%rcx,8)\n";
                } else {
                    out << "\tmovq %rdx, (%rax,%rcx,8)\n";
                }
            } else {
                out << "\tmovq %rdx, (%rax,%rcx,8)\n";
            }
        }
    }

    void Program::gen_free(std::ostream &out, const Instruction &i) {
        if (!isVariable(i.op1.op)) {
            throw mx::Exception("FREE argument must be a variable");
        }
        Variable &v = getVariable(i.op1.op);
        if (v.type != VarType::VAR_POINTER) {
            throw mx::Exception("FREE argument must be a pointer");
        }

        sysv_emitLoadVar(out, "%rdi", i.op1);
        out << "\ttest %rdi, %rdi\n";
        out << "\tjz 1f\n";
        sysv_emitAlignedCall(out, "free");
        sysv_emitStoreVarImm(out, "0", i.op1);
        out << "1:\n";
        v.var_value.owns = false;
    }

    void Program::gen_to_int(std::ostream &out, const Instruction &i) {
        if (!isVariable(i.op1.op)) {
            throw mx::Exception("to_int requires destination variable (dest int)");
        }
        if (i.op2.op.empty()) {
            throw mx::Exception("to_int requires source operand");
        }

        Variable &dest = getVariable(i.op1.op);
        if (dest.type != VarType::VAR_INTEGER) {
            throw mx::Exception("to_int: first argument must be an integer variable");
        }

        if (isVariable(i.op2.op)) {
            Variable &src = getVariable(i.op2.op);
            switch (src.type) {
            case VarType::VAR_INTEGER:
            case VarType::VAR_POINTER:
            case VarType::VAR_EXTERN: {
                auto ra_src = sysv_reg_vars.find(i.op2.op);
                if (ra_src != sysv_reg_vars.end()) {
                    out << "\tmovq " << ra_src->second << ", %rax\n";
                } else {
                    out << "\tmovq " << getPlatformSymbolName(getMangledName(i.op2)) << "(%rip), %rax\n";
                }
                sysv_emitStoreVar(out, "%rax", i.op1);
                break;
            }

            case VarType::VAR_BYTE:
                out << "\tmovzbq " << getPlatformSymbolName(getMangledName(i.op2)) << "(%rip), %rax\n";
                sysv_emitStoreVar(out, "%rax", i.op1);
                break;

            case VarType::VAR_FLOAT:
                out << "\tmovsd " << getPlatformSymbolName(getMangledName(i.op2)) << "(%rip), %xmm0\n";
                out << "\tcvttsd2si %xmm0, %rax\n";
                sysv_emitStoreVar(out, "%rax", i.op1);
                break;

            case VarType::VAR_STRING:
                out << "\tleaq " << getPlatformSymbolName(getMangledName(i.op2)) << "(%rip), %rdi\n";
                out << "\tmovq %rsp, %rbx\n";
                out << "\tandq $-16, %rsp\n";
                out << "\tcall " << getPlatformSymbolName("atol") << "\n";
                out << "\tmovq %rbx, %rsp\n";
                sysv_emitStoreVar(out, "%rax", i.op1);
                break;

            default:
                throw mx::Exception("to_int: unsupported source variable type");
            }
        } else if (i.op2.type == OperandType::OP_CONSTANT) {
            out << "\tmovq $" << i.op2.op << ", %rax\n";
            sysv_emitStoreVar(out, "%rax", i.op1);
        } else {
            throw mx::Exception("to_int: unsupported source operand");
        }
    }
    void Program::gen_to_float(std::ostream &out, const Instruction &i) {
        if (!isVariable(i.op1.op)) {
            throw mx::Exception("to_float requires destination variable (dest float)");
        }
        if (i.op2.op.empty()) {
            throw mx::Exception("to_float requires source operand");
        }

        Variable &dest = getVariable(i.op1.op);
        if (dest.type != VarType::VAR_FLOAT) {
            throw mx::Exception("to_float: first argument must be a float variable");
        }

        if (isVariable(i.op2.op)) {
            Variable &src = getVariable(i.op2.op);
            switch (src.type) {
            case VarType::VAR_FLOAT:
                out << "\tmovsd " << getPlatformSymbolName(getMangledName(i.op2)) << "(%rip), %xmm0\n";
                out << "\tmovsd %xmm0, " << getPlatformSymbolName(getMangledName(i.op1)) << "(%rip)\n";
                break;

            case VarType::VAR_INTEGER:
            case VarType::VAR_POINTER:
            case VarType::VAR_EXTERN: {
                auto ra_src = sysv_reg_vars.find(i.op2.op);
                if (ra_src != sysv_reg_vars.end()) {
                    out << "\tmovq " << ra_src->second << ", %rax\n";
                } else {
                    out << "\tmovq " << getPlatformSymbolName(getMangledName(i.op2)) << "(%rip), %rax\n";
                }
                out << "\tcvtsi2sd %rax, %xmm0\n";
                out << "\tmovsd %xmm0, " << getPlatformSymbolName(getMangledName(i.op1)) << "(%rip)\n";
                break;
            }

            case VarType::VAR_BYTE:
                out << "\tmovzbq " << getPlatformSymbolName(getMangledName(i.op2)) << "(%rip), %rax\n";
                out << "\tcvtsi2sd %rax, %xmm0\n";
                out << "\tmovsd %xmm0, " << getPlatformSymbolName(getMangledName(i.op1)) << "(%rip)\n";
                break;

            case VarType::VAR_STRING:
                out << "\tleaq " << getPlatformSymbolName(getMangledName(i.op2)) << "(%rip), %rdi\n";
                out << "\tmovq %rsp, %rbx\n";
                out << "\tandq $-16, %rsp\n";
                out << "\tcall " << getPlatformSymbolName("atof") << "\n";
                out << "\tmovq %rbx, %rsp\n";
                out << "\tmovsd %xmm0, " << getPlatformSymbolName(getMangledName(i.op1)) << "(%rip)\n";
                break;

            default:
                throw mx::Exception("to_float: unsupported source variable type");
            }
        } else if (i.op2.type == OperandType::OP_CONSTANT) {
            out << "\tmovq $" << i.op2.op << ", %rax\n";
            out << "\tcvtsi2sd %rax, %xmm0\n";
            out << "\tmovsd %xmm0, " << getPlatformSymbolName(getMangledName(i.op1)) << "(%rip)\n";
        } else {
            throw mx::Exception("to_float: unsupported source operand");
        }
    }

    void Program::gen_div(std::ostream &out, const Instruction &i) {
        auto nonzero_constant = [&](const Operand &divisor) {
            if (divisor.type != OperandType::OP_CONSTANT || isVariable(divisor.op))
                return false;
            try {
                size_t parsed = 0;
                const auto value = std::stoll(divisor.op, &parsed, 0);
                return parsed == divisor.op.size() && value != 0;
            } catch (const std::exception &) {
                return false;
            }
        };
        if (i.op3.op.empty()) {
            if (isVariable(i.op1.op)) {
                Variable &v = getVariable(i.op1.op);
                if (v.type == VarType::VAR_INTEGER) {
                    generateLoadVar(out, VarType::VAR_INTEGER, "%rax", i.op1);
                    generateLoadVar(out, VarType::VAR_INTEGER, "%rcx", i.op2);
                    if (!nonzero_constant(i.op2)) out << "\tcmpq $0, %rcx\n\tje 1f\n";
                    out << "\tcqto\n";
                    out << "\tidivq %rcx\n";
                    if (!nonzero_constant(i.op2)) out << "\tjmp 2f\n1:\n\txor %eax, %eax\n2:\n";
                    sysv_emitStoreVar(out, "%rax", i.op1);
                } else if (v.type == VarType::VAR_FLOAT) {
                    generateLoadVar(out, VarType::VAR_FLOAT, "%xmm0", i.op1);
                    generateLoadVar(out, VarType::VAR_FLOAT, "%xmm1", i.op2);
                    out << "\txorpd %xmm2, %xmm2\n";
                    out << "\tucomisd %xmm2, %xmm1\n";
                    out << "\tje 1f\n";
                    out << "\tdivsd %xmm1, %xmm0\n";
                    out << "\tjmp 2f\n";
                    out << "1:\n";
                    out << "\txorpd %xmm0, %xmm0\n";
                    out << "2:\n";
                    out << "\tmovsd %xmm0, " << getMangledName(i.op1) << "(%rip)\n";
                } else {
                    throw mx::Exception("DIV: unsupported variable type");
                }
            } else {
                throw mx::Exception("DIV: first argument must be a variable");
            }
        } else {
            if (isVariable(i.op1.op)) {
                Variable &v = getVariable(i.op1.op);
                if (v.type == VarType::VAR_INTEGER) {
                    generateLoadVar(out, VarType::VAR_INTEGER, "%rax", i.op2);
                    generateLoadVar(out, VarType::VAR_INTEGER, "%rcx", i.op3);
                    if (!nonzero_constant(i.op3)) out << "\tcmpq $0, %rcx\n\tje 1f\n";
                    out << "\tcqto\n";
                    out << "\tidivq %rcx\n";
                    if (!nonzero_constant(i.op3)) out << "\tjmp 2f\n1:\n\txor %eax, %eax\n2:\n";
                    sysv_emitStoreVar(out, "%rax", i.op1);
                } else if (v.type == VarType::VAR_FLOAT) {
                    generateLoadVar(out, VarType::VAR_FLOAT, "%xmm0", i.op2);
                    generateLoadVar(out, VarType::VAR_FLOAT, "%xmm1", i.op3);
                    out << "\txorpd %xmm2, %xmm2\n";
                    out << "\tucomisd %xmm2, %xmm1\n";
                    out << "\tje 1f\n";
                    out << "\tdivsd %xmm1, %xmm0\n";
                    out << "\tjmp 2f\n";
                    out << "1:\n";
                    out << "\txorpd %xmm0, %xmm0\n";
                    out << "2:\n";
                    out << "\tmovsd %xmm0, " << getMangledName(i.op1) << "(%rip)\n";
                } else {
                    throw mx::Exception("DIV: unsupported variable type");
                }
            } else {
                throw mx::Exception("DIV: first argument must be a variable");
            }
        }
    }

    void Program::gen_mod(std::ostream &out, const Instruction &i) {
        if (i.op3.op.empty()) {
            if (isVariable(i.op1.op)) {
                Variable &v = getVariable(i.op1.op);
                if (v.type == VarType::VAR_INTEGER) {
                    generateLoadVar(out, VarType::VAR_INTEGER, "%rax", i.op1);
                    generateLoadVar(out, VarType::VAR_INTEGER, "%rcx", i.op2);
                    out << "\tcmpq $0, %rcx\n";
                    out << "\tje 1f\n";
                    out << "\tcqto\n";
                    out << "\tidivq %rcx\n";
                    out << "\tjmp 2f\n";
                    out << "1:\n";
                    out << "\txor %edx, %edx\n";
                    out << "2:\n";
                    sysv_emitStoreVar(out, "%rdx", i.op1);
                } else {
                    throw mx::Exception("MOD only supports integer variables");
                }
            } else {
                throw mx::Exception("MOD: first argument must be a variable");
            }
        } else {
            if (isVariable(i.op1.op)) {
                Variable &v = getVariable(i.op1.op);
                if (v.type == VarType::VAR_INTEGER) {
                    generateLoadVar(out, VarType::VAR_INTEGER, "%rax", i.op2);
                    generateLoadVar(out, VarType::VAR_INTEGER, "%rcx", i.op3);
                    out << "\tcmpq $0, %rcx\n";
                    out << "\tje 1f\n";
                    out << "\tcqto\n";
                    out << "\tidivq %rcx\n";
                    out << "\tjmp 2f\n";
                    out << "1:\n";
                    out << "\txor %edx, %edx\n";
                    out << "2:\n";
                    sysv_emitStoreVar(out, "%rdx", i.op1);
                } else {
                    throw mx::Exception("MOD only supports integer variables");
                }
            } else {
                throw mx::Exception("MOD: first argument must be a variable");
            }
        }
    }

    void Program::gen_getline(std::ostream &out, const Instruction &i) {
        if (!isVariable(i.op1.op)) {
            throw mx::Exception("GETLINE destination must be a variable");
        }
        Variable &dest = getVariable(i.op1.op);
        if (dest.type != VarType::VAR_STRING || dest.var_value.buffer_size == 0) {
            throw mx::Exception("GETLINE destination must be a string buffer variable");
        }
        static int over_count = 0;
        out << "\tleaq " << getMangledName(i.op1) << "(%rip), %rdi\n";
        out << "\tmovq $" << dest.var_value.buffer_size << ", %rsi\n";
        if (platform == Platform::DARWIN)
            out << "\tmovq ___stdinp@GOTPCREL(%rip), %rdx\n\tmovq (%rdx), %rdx\n";
        else
            out << "\tmovq stdin(%rip), %rdx\n";
        out << "\tmovq %rsp, %rbx\n";
        out << "\tandq $-16, %rsp\n";
        out << "\tcall " << getPlatformSymbolName("fgets") << "\n";
        out << "\tmovq %rbx, %rsp\n";
        out << "\ttestq %rax, %rax\n\tjz .over" << over_count << "\n";
        out << "\tleaq " << getMangledName(i.op1) << "(%rip), %rdi\n";
        out << "\tmovq %rsp, %rbx\n";
        out << "\tandq $-16, %rsp\n";
        out << "\tcall " << getPlatformSymbolName("strlen") << "\n";
        out << "\tmovq %rbx, %rsp\n";
        out << "\tmovq %rax, %rcx\n";
        out << "\tcmp $0, %rax\n";
        out << "\tje .over" << over_count << "\n";
        out << "\tsub $1, %rcx\n";
        out << "\tleaq " << getMangledName(i.op1) << "(%rip), %rdi\n";
        out << "\tcmpb $10, (%rdi, %rcx, 1)\n\tjne .over" << over_count << "\n";
        out << "\tmovb $0, (%rdi, %rcx, 1)\n";
        out << ".over" << over_count << ": \n";
        over_count++;
    }

    void Program::gen_bitop(std::ostream &out, const std::string &opc, const Instruction &i) {
        if (!isVariable(i.op1.op))
            throw mx::Exception("First argument of bitop instruction must be a variable.");
        Variable &v = getVariable(i.op1.op);
        if (v.type != VarType::VAR_INTEGER)
            throw mx::Exception("Bitwise operations only supported for integer variables");
        const Operand &lhs = i.op3.op.empty() ? i.op1 : i.op2;
        const Operand &rhs = i.op3.op.empty() ? i.op2 : i.op3;
        generateLoadVar(out, VarType::VAR_INTEGER, "%rax", lhs);
        generateLoadVar(out, VarType::VAR_INTEGER, "%rcx", rhs);
        out << "\t" << opc << "q %rcx, %rax\n";
        sysv_emitStoreVar(out, "%rax", i.op1);
    }

    void Program::gen_not(std::ostream &out, const Instruction &i) {
        if (!i.op1.op.empty()) {
            if (isVariable(i.op1.op)) {
                Variable &v = getVariable(i.op1.op);
                if (v.type != VarType::VAR_INTEGER) {
                    throw mx::Exception("NOT instruction expect integer variable");
                }
                generateLoadVar(out, VarType::VAR_INTEGER, "%rax", i.op1);
                out << "\ttestq %rax, %rax\n";
                out << "\tsete %al\n";
                out << "\tmovzbq %al, %rax\n";
                sysv_emitStoreVar(out, "%rax", i.op1);
            } else {
                throw mx::Exception("NOT instruction requires variable");
            }
        } else {
            throw mx::Exception("NOT instruction requires operand");
        }
    }

    /**
     * @brief Emit x86-64 PUSH for a variable or constant.
     *
     * Handles integer/pointer (pushq), string (lea+pushq), and float
     * variables.  Floating-point values are pushed via
     * `movsd var(%rip), %xmm0; subq $8, %rsp; movsd %xmm0, (%rsp)`
     * since x86 PUSH cannot operate directly on XMM registers.
     *
     * @param out  Assembly output stream.
     * @param i    Instruction whose op1 is the value to push.
     */
    void Program::gen_push(std::ostream &out, const Instruction &i) {
        if (isVariable(i.op1.op)) {
            Variable &v = getVariable(i.op1.op);
            if (v.type == VarType::VAR_INTEGER || v.type == VarType::VAR_POINTER || v.type == VarType::VAR_EXTERN) {
                sysv_emitLoadVar(out, "%rax", i.op1);
                out << "\tpushq %rax\n";
            } else if (v.type == VarType::VAR_STRING) {
                out << "\tleaq " << getMangledName(i.op1) << "(%rip), %rax\n";
                out << "\tpushq %rax\n";
            } else if (v.type == VarType::VAR_FLOAT) {
                out << "\tmovsd " << getMangledName(i.op1) << "(%rip), %xmm0\n";
                out << "\tsubq $8, %rsp\n";
                out << "\tmovsd %xmm0, (%rsp)\n";
            } else {
                throw mx::Exception("PUSH only supports integer, pointer, or float variables");
            }
        } else if (i.op1.type == OperandType::OP_CONSTANT) {
            out << "\tmovq $" << i.op1.op << ", %rax\n";
            out << "\tpushq %rax\n";
        } else {
            throw mx::Exception("PUSH argument must be a variable or integer constant");
        }
    }

    /**
     * @brief Emit x86-64 POP into a variable.
     *
     * Handles integer (popq + store), pointer/extern (popq + movq), and
     * float variables.  Floating-point values are popped via
     * `movsd (%rsp), %xmm0; addq $8, %rsp; movsd %xmm0, var(%rip)`
     * mirroring the SSE push sequence in gen_push().
     *
     * @param out  Assembly output stream.
     * @param i    Instruction whose op1 is the destination variable.
     */
    void Program::gen_pop(std::ostream &out, const Instruction &i) {
        if (!isVariable(i.op1.op)) {
            throw mx::Exception("POP destination must be a variable");
        }
        Variable &v = getVariable(i.op1.op);
        if (v.type == VarType::VAR_INTEGER) {
            out << "\tpopq %rax\n";
            sysv_emitStoreVar(out, "%rax", i.op1);
        } else if (v.type == VarType::VAR_POINTER || v.type == VarType::VAR_EXTERN) {
            out << "\tpopq %rax\n";
            sysv_emitStoreVar(out, "%rax", i.op1);
        } else if (v.type == VarType::VAR_FLOAT) {
            out << "\tmovsd (%rsp), %xmm0\n";
            out << "\taddq $8, %rsp\n";
            out << "\tmovsd %xmm0, " << getMangledName(i.op1) << "(%rip)\n";
        } else {
            throw mx::Exception("POP only supports integer, pointer, or float variables");
        }
    }

    void Program::gen_stack_load(std::ostream &out, const Instruction &i) {
        if (!isVariable(i.op1.op)) {
            throw mx::Exception("stack_load, requires first argument to be a variable.");
        }
        Variable &dest = getVariable(i.op1.op);
        if (i.op2.op.empty()) {
            throw mx::Exception("stack_load, requires second argument");
        }
        generateLoadVar(out, dest.type, "%rax", i.op2);
        out << "\tmovq (%rsp, %rax, 8), " << "%rcx\n";
        sysv_emitStoreVar(out, "%rcx", i.op1);
    }

    void Program::gen_stack_store(std::ostream &out, const Instruction &i) {
        if (!isVariable(i.op1.op)) {
            throw mx::Exception("stack_store, requires first argument to be a variable.");
        }
        Variable &dest = getVariable(i.op1.op);
        if (i.op2.op.empty()) {
            throw mx::Exception("stack_store, requires second argument");
        }
        generateLoadVar(out, dest.type, "%rax", i.op2);
        sysv_emitLoadVar(out, "%rcx", i.op1);
        out << "\tmovq %rcx, (%rsp, %rax, 8)\n";
    }

    void Program::gen_stack_sub(std::ostream &out, const Instruction &i) {
        if (!i.op1.op.empty()) {
            if (isVariable(i.op1.op)) {
                sysv_emitLoadVar(out, "%rcx", i.op1);
            } else {
                out << "\tmovq $" << i.op1.op << ", %rcx\n";
            }
        } else {
            out << "\tmovq $1, %rcx\n";
        }
        out << "\tshl $3, %rcx\n";
        out << "\taddq %rcx, %rsp\n";
    }

    int Program::generateLoadVar(std::ostream &out, int r, const Operand &op) {
        int count = 0;

        if (isVariable(op.op)) {
            if (op.type != OperandType::OP_VARIABLE) {
                throw mx::Exception("Operand expected variable instead I found: " + op.op);
            }
            Variable &v = getVariable(op.op);

            std::string reg = getRegisterByIndex(r, v.type);
            switch (v.type) {
            case VarType::VAR_INTEGER:
            case VarType::VAR_POINTER:
            case VarType::VAR_EXTERN: {
                auto ra = sysv_reg_vars.find(op.op);
                if (ra != sysv_reg_vars.end()) {
                    if (ra->second != reg)
                        out << "\tmovq " << ra->second << ", " << reg << "\n";
                } else {
                    out << "\tmovq " << getPlatformSymbolName(getMangledName(op)) << "(%rip), " << reg << "\n";
                }
                count = 0;
                break;
            }
            case VarType::VAR_FLOAT:
                out << "\tmovsd " << getPlatformSymbolName(getMangledName(op)) << "(%rip), " << reg << "\n";
                count = 1;
                break;
            case VarType::VAR_STRING:
                count = 0;
                out << "\tleaq " << getPlatformSymbolName(getMangledName(op)) << "(%rip), " << reg << "\n";
                break;
            case VarType::VAR_BYTE:
                count = 0;
                out << "\tmovzbq " << getPlatformSymbolName(getMangledName(op)) << "(%rip), " << reg << "\n";
                break;
            default:
                break;
            }
        } else {
            if (op.type == OperandType::OP_CONSTANT) {
                out << "\tmovq $" << op.op << ", " << getRegisterByIndex(r, VarType::VAR_INTEGER) << "\n";
            }
        }
        return count;
    }

    int Program::generateLoadVar(std::ostream &out, VarType reqType, std::string reg, const Operand &op) {
        int count = 0;
        if (isVariable(op.op)) {
            if (op.type != OperandType::OP_VARIABLE) {
                throw mx::Exception("Operand expected variable instead I found: " + op.op);
            }
            Variable &v = getVariable(op.op);
            if (reqType == VarType::VAR_FLOAT) {
                if (v.type == VarType::VAR_FLOAT) {
                    out << "\tmovsd " << getPlatformSymbolName(getMangledName(op)) << "(%rip), " << reg << "\n";
                    count = 1;
                } else if (v.type == VarType::VAR_INTEGER || v.type == VarType::VAR_POINTER || v.type == VarType::VAR_EXTERN) {
                    auto ra = sysv_reg_vars.find(op.op);
                    if (ra != sysv_reg_vars.end()) {
                        out << "\tmovq " << ra->second << ", %rax\n";
                    } else {
                        out << "\tmovq " << getPlatformSymbolName(getMangledName(op)) << "(%rip), %rax\n";
                    }
                    out << "\tcvtsi2sd %rax, " << reg << "\n";
                    count = 1;
                } else if (v.type == VarType::VAR_BYTE) {
                    out << "\tmovzbq " << getPlatformSymbolName(getMangledName(op)) << "(%rip), %rax\n";
                    out << "\tcvtsi2sd %rax, " << reg << "\n";
                    count = 1;
                } else if (v.type == VarType::VAR_STRING) {
                    out << "\tleaq " << getPlatformSymbolName(getMangledName(op)) << "(%rip), %rdi\n";
                    out << "\tmovq %rsp, %rbx\n";
                    out << "\tandq $-16, %rsp\n";
                    out << "\tcall " << getPlatformSymbolName("atof") << "\n";
                    out << "\tmovq %rbx, %rsp\n";
                    out << "\tmovsd %xmm0, " << reg << "\n";
                    count = 1;
                } else {
                    throw mx::Exception("LoadVar: unsupported source type for float");
                }
                return count;
            }

            if (reqType == VarType::VAR_INTEGER || reqType == VarType::VAR_POINTER || reqType == VarType::VAR_EXTERN) {
                if (v.type == VarType::VAR_INTEGER || v.type == VarType::VAR_POINTER || v.type == VarType::VAR_EXTERN) {
                    auto ra = sysv_reg_vars.find(op.op);
                    if (ra != sysv_reg_vars.end()) {
                        if (ra->second != reg)
                            out << "\tmovq " << ra->second << ", " << reg << "\n";
                    } else {
                        out << "\tmovq " << getPlatformSymbolName(getMangledName(op)) << "(%rip), " << reg << "\n";
                    }
                } else if (v.type == VarType::VAR_BYTE) {
                    out << "\tmovzbq " << getPlatformSymbolName(getMangledName(op)) << "(%rip), " << reg << "\n";
                } else if (v.type == VarType::VAR_FLOAT) {
                    out << "\tcvttsd2si " << getPlatformSymbolName(getMangledName(op)) << "(%rip), " << reg << "\n";
                } else if (v.type == VarType::VAR_STRING) {
                    out << "\tleaq " << getPlatformSymbolName(getMangledName(op)) << "(%rip), %rdi\n";
                    out << "\tmovq %rsp, %rbx\n";
                    out << "\tandq $-16, %rsp\n";
                    out << "\tcall " << getPlatformSymbolName("atol") << "\n";
                    out << "\tmovq %rbx, %rsp\n";
                    out << "\tmovq %rax, " << reg << "\n";
                } else {
                    throw mx::Exception("LoadVar: unsupported source type for integer");
                }
                return count;
            }

            if (reqType == VarType::VAR_STRING) {
                if (v.type == VarType::VAR_STRING) {
                    out << "\tleaq " << getPlatformSymbolName(getMangledName(op)) << "(%rip), " << reg << "\n";
                } else if (v.type == VarType::VAR_INTEGER || v.type == VarType::VAR_POINTER || v.type == VarType::VAR_EXTERN) {
                    auto ra = sysv_reg_vars.find(op.op);
                    if (ra != sysv_reg_vars.end()) {
                        if (ra->second != reg)
                            out << "\tmovq " << ra->second << ", " << reg << "\n";
                    } else {
                        out << "\tmovq " << getPlatformSymbolName(getMangledName(op)) << "(%rip), " << reg << "\n";
                    }
                } else {
                    throw mx::Exception("LoadVar: unsupported source type for string");
                }
                return count;
            }

            switch (v.type) {
            case VarType::VAR_INTEGER:
            case VarType::VAR_POINTER:
            case VarType::VAR_EXTERN: {
                auto ra = sysv_reg_vars.find(op.op);
                if (ra != sysv_reg_vars.end()) {
                    if (ra->second != reg)
                        out << "\tmovq " << ra->second << ", " << reg << "\n";
                } else {
                    out << "\tmovq " << getPlatformSymbolName(getMangledName(op)) << "(%rip), " << reg << "\n";
                }
                count = 0;
                break;
            }
            case VarType::VAR_BYTE:
                out << "\tmovzbq " << getPlatformSymbolName(getMangledName(op)) << "(%rip), " << reg << "\n";
                break;
            case VarType::VAR_FLOAT:
                out << "\tmovsd " << getPlatformSymbolName(getMangledName(op)) << "(%rip), " << reg << "\n";
                count = 1;
                break;
            case VarType::VAR_STRING:
                out << "\tleaq " << getPlatformSymbolName(getMangledName(op)) << "(%rip), " << reg << "\n";
                break;
            default:
                break;
            }
        } else {
            if (op.type == OperandType::OP_CONSTANT) {
                if (reqType == VarType::VAR_INTEGER || reqType == VarType::VAR_POINTER || reqType == VarType::VAR_EXTERN) {
                    out << "\tmovq $" << op.op << ", " << reg << "\n";
                } else if (reqType == VarType::VAR_FLOAT) {
                    out << "\tmovq $" << op.op << ", %rax\n";
                    out << "\tcvtsi2sd %rax, " << reg << "\n";
                    count = 1;
                } else if (reqType == VarType::VAR_STRING) {
                    out << "\tmovq $" << op.op << ", " << reg << "\n";
                } else {
                    out << "\tmovq $" << op.op << ", " << reg << "\n";
                }
            }
        }
        return count;
    }

    std::string Program::getRegisterByIndex(int index, VarType type) {
        if (index < 6 && (type == VarType::VAR_INTEGER || type == VarType::VAR_STRING || type == VarType::VAR_POINTER || type == VarType::VAR_EXTERN || type == VarType::VAR_BYTE)) {
            static const char *reg[] = {"%rdi", "%rsi", "%rdx", "%rcx", "%r8", "%r9"};
            return reg[index];
        } else if (index < 9 && type == VarType::VAR_FLOAT) {
            return "%xmm" + std::to_string(xmm_offset++);
        }
        return "[stack]";
    }

    void Program::gen_print(std::ostream &out, const Instruction &i) {
        xmm_offset = 0;
        out << "\tleaq " << getMangledName(i.op1) << "(%rip), %rdi\n";
        std::vector<Operand> args;
        if (!i.op2.op.empty())
            args.push_back(i.op2);
        if (!i.op3.op.empty())
            args.push_back(i.op3);
        for (const auto &v : i.vop) {
            if (!v.op.empty())
                args.push_back(v);
        }

        out << "\tmovq %rsp, %rbx\n";
        out << "\tandq $-16, %rsp\n";

        // printf has already consumed the first integer argument register
        // (%rdi) for the format string.  Floating-point arguments still start
        // at %xmm0, and each register class advances independently under the
        // System V ABI.
        struct PrintArgument {
            Operand operand;
            VarType type;
            bool floating;
            int register_index;
            size_t stack_index;
        };
        std::vector<PrintArgument> locations;
        std::vector<size_t> stack_locations;
        int integer_register = 1;
        int float_register = 0;
        for (const auto &arg : args) {
            const VarType type = isVariable(arg.op) ? getVariable(arg.op).type : VarType::VAR_INTEGER;
            const bool floating = type == VarType::VAR_FLOAT;
            int register_index = -1;
            if (floating) {
                if (float_register < 8)
                    register_index = float_register++;
            } else if (integer_register < 6) {
                register_index = integer_register++;
            }
            const size_t stack_index = register_index < 0 ? stack_locations.size() : 0;
            if (register_index < 0)
                stack_locations.push_back(locations.size());
            locations.push_back({arg, type, floating, register_index, stack_index});
        }

        if (!stack_locations.empty()) {
            const size_t stack_bytes = stack_locations.size() * 8;
            const size_t aligned = (stack_bytes + 15) & ~(size_t)15;
            out << "\tsubq $" << aligned << ", %rsp\n";
        }

        int total = 0;
        for (const auto &location : locations) {
            if (location.register_index < 0 && location.floating) {
                generateLoadVar(out, VarType::VAR_FLOAT, "%xmm0", location.operand);
                out << "\tmovsd %xmm0, " << (location.stack_index * 8) << "(%rsp)\n";
            } else if (location.register_index < 0) {
                generateLoadVar(out, location.type, "%rax", location.operand);
                out << "\tmovq %rax, " << (location.stack_index * 8) << "(%rsp)\n";
            }
        }
        for (const auto &location : locations) {
            if (location.register_index >= 0) {
                if (location.floating) {
                    generateLoadVar(out, VarType::VAR_FLOAT,
                                    "%xmm" + std::to_string(location.register_index),
                                    location.operand);
                    ++total;
                } else {
                    generateLoadVar(out, location.type,
                                    getRegisterByIndex(location.register_index, location.type),
                                    location.operand);
                }
            }
        }
        if (total == 0) {
            out << "\txor %eax, %eax\n";
        } else {
            out << "\tmovb $" << total << ", %al\n";
        }
        out << "\tcall " << getPlatformSymbolName("printf") << "\n";
        out << "\tmovq %rbx, %rsp\n";
    }

    void Program::gen_jmp(std::ostream &out, const Instruction &i) {
        if (!i.op1.op.empty()) {
            auto pos = labels.find(i.op1.op);
            if (pos == labels.end()) {
                throw mx::Exception("Jump instruction must have valid label: " + i.op1.op);
            }
            const char *mnem = nullptr;
            switch (i.instruction) {
            case JMP:
                mnem = "jmp";
                break;
            case JE:
                mnem = "je";
                break;
            case JNE:
                mnem = "jne";
                break;
            case JZ:
                mnem = "jz";
                break;
            case JNZ:
                mnem = "jnz";
                break;

            case JL:
                mnem = (last_cmp_type == CMP_FLOAT) ? "jb" : "jl";
                break;
            case JLE:
                mnem = (last_cmp_type == CMP_FLOAT) ? "jbe" : "jle";
                break;
            case JG:
                mnem = (last_cmp_type == CMP_FLOAT) ? "ja" : "jg";
                break;
            case JGE:
                mnem = (last_cmp_type == CMP_FLOAT) ? "jae" : "jge";
                break;
            case JA:
                mnem = "ja";
                break;
            case JB:
                mnem = "jb";
                break;
            default:
                throw mx::Exception("Invalid jump opcode for gen_jmp");
            }
            out << "\t" << mnem << " ." << i.op1.op << "\n";
        } else {
            throw mx::Exception("Jump instruction must have label: " + i.op1.op);
        }
    }

    void Program::gen_cmp(std::ostream &out, const Instruction &i) {
        if (i.op2.op.empty()) {
            throw mx::Exception("CMP requires two operands");
        }

        VarType type1 = VarType::VAR_INTEGER;
        VarType type2 = VarType::VAR_INTEGER;
        if (isVariable(i.op1.op)) {
            type1 = getVariable(i.op1.op).type;
        }
        if (isVariable(i.op2.op)) {
            type2 = getVariable(i.op2.op).type;
        }

        if (type1 == VarType::VAR_FLOAT || type2 == VarType::VAR_FLOAT) {
            generateLoadVar(out, VarType::VAR_FLOAT, "%xmm0", i.op1);
            generateLoadVar(out, VarType::VAR_FLOAT, "%xmm1", i.op2);
            out << "\tcomisd %xmm1, %xmm0\n";
            last_cmp_type = CMP_FLOAT;

        } else if (sysv_reg_vars.contains(i.op1.op) && sysv_reg_vars.contains(i.op2.op)) {
            out << "\tcmpq " << sysv_reg_vars.at(i.op2.op) << ", " << sysv_reg_vars.at(i.op1.op) << "\n";
            last_cmp_type = CMP_INTEGER;
        } else if (type1 == VarType::VAR_POINTER && (type2 == VarType::VAR_INTEGER || type2 == VarType::VAR_BYTE)) {
            generateLoadVar(out, type1, "%rax", i.op1);
            generateLoadVar(out, type2, "%rcx", i.op2);
            out << "\tcmpq %rcx, %rax\n";
            last_cmp_type = CMP_INTEGER;
        } else if (i.op2.type == OperandType::OP_CONSTANT && sysv_immediate(i.op2.op) && isVariable(i.op1.op)) {
            auto ra = sysv_reg_vars.find(i.op1.op);
            if (ra != sysv_reg_vars.end()) {
                out << "\tcmpq $" << i.op2.op << ", " << ra->second << "\n";
            } else if (type1 == VarType::VAR_BYTE) {
                out << "\tmovzbq " << getMangledName(i.op1) << "(%rip), %rax\n";
                out << "\tcmpq $" << i.op2.op << ", %rax\n";
            } else {
                out << "\tcmpq $" << i.op2.op << ", " << getMangledName(i.op1) << "(%rip)\n";
            }
            last_cmp_type = CMP_INTEGER;
        } else {
            generateLoadVar(out, type1, "%rax", i.op1);
            generateLoadVar(out, type2, "%rcx", i.op2);
            out << "\tcmpq %rcx, %rax\n";
            last_cmp_type = CMP_INTEGER;
        }
    }

    void Program::gen_fcmp(std::ostream &out, const Instruction &i) {
        if (i.op2.op.empty()) {
            throw mx::Exception("FCMP requires two operands");
        }

        generateLoadVar(out, VarType::VAR_FLOAT, "%xmm0", i.op1);
        generateLoadVar(out, VarType::VAR_FLOAT, "%xmm1", i.op2);
        out << "\tcomisd %xmm1, %xmm0\n";
        last_cmp_type = CMP_FLOAT;
    }

    void Program::gen_jae(std::ostream &out, const Instruction &i) {
        out << "\tjae ." << i.op1.op << "\n";
    }

    void Program::gen_jbe(std::ostream &out, const Instruction &i) {
        out << "\tjbe ." << i.op1.op << "\n";
    }

    void Program::gen_jc(std::ostream &out, const Instruction &i) {
        out << "\tjc ." << i.op1.op << "\n";
    }

    void Program::gen_jnc(std::ostream &out, const Instruction &i) {
        out << "\tjnc ." << i.op1.op << "\n";
    }

    void Program::gen_jp(std::ostream &out, const Instruction &i) {
        out << "\tjp ." << i.op1.op << "\n";
    }

    void Program::gen_jnp(std::ostream &out, const Instruction &i) {
        out << "\tjnp ." << i.op1.op << "\n";
    }

    void Program::gen_jo(std::ostream &out, const Instruction &i) {
        out << "\tjo ." << i.op1.op << "\n";
    }

    void Program::gen_jno(std::ostream &out, const Instruction &i) {
        out << "\tjno ." << i.op1.op << "\n";
    }

    void Program::gen_js(std::ostream &out, const Instruction &i) {
        out << "\tjs ." << i.op1.op << "\n";
    }

    void Program::gen_jns(std::ostream &out, const Instruction &i) {
        out << "\tjns ." << i.op1.op << "\n";
    }

    void Program::gen_mov(std::ostream &out, const Instruction &i) {
        if (!isVariable(i.op1.op)) {
            throw mx::Exception("MOV destination must be a variable: " + i.op1.op);
        }
        Variable &dest = getVariable(i.op1.op);

        if (isVariable(i.op2.op)) {
            Variable &src = getVariable(i.op2.op);
            if (dest.type == VarType::VAR_FLOAT && src.type == VarType::VAR_FLOAT) {
                out << "\tmovsd " << getMangledName(i.op2) << "(%rip), %xmm0\n";
                out << "\tmovsd %xmm0, " << getMangledName(i.op1) << "(%rip)\n";
            } else if (dest.type == VarType::VAR_FLOAT && src.type != VarType::VAR_FLOAT) {
                if (src.type == VarType::VAR_BYTE) {
                    out << "\tmovzbq " << getMangledName(i.op2) << "(%rip), %rax\n";
                    out << "\tcvtsi2sd %rax, %xmm0\n";
                } else if (src.type == VarType::VAR_STRING) {
                    out << "\tleaq " << getMangledName(i.op2) << "(%rip), %rdi\n";
                    out << "\tmovq %rsp, %rbx\n";
                    out << "\tandq $-16, %rsp\n";
                    out << "\tcall " << getPlatformSymbolName("atof") << "\n";
                    out << "\tmovq %rbx, %rsp\n";
                } else {
                    sysv_emitLoadVar(out, "%rax", i.op2);
                    out << "\tcvtsi2sd %rax, %xmm0\n";
                }
                out << "\tmovsd %xmm0, " << getMangledName(i.op1) << "(%rip)\n";
            } else if (dest.type != VarType::VAR_FLOAT && src.type == VarType::VAR_FLOAT) {
                out << "\tmovsd " << getMangledName(i.op2) << "(%rip), %xmm0\n";
                out << "\tcvttsd2si %xmm0, %rax\n";
                if (dest.type == VarType::VAR_BYTE) {
                    out << "\tmovb %al, " << getMangledName(i.op1) << "(%rip)\n";
                } else {
                    sysv_emitStoreVar(out, "%rax", i.op1);
                }
            } else if (dest.type == VarType::VAR_POINTER && src.type == VarType::VAR_STRING) {
                out << "\tleaq " << getMangledName(i.op2) << "(%rip), %rax\n";
                out << "\tmovq %rax, " << getMangledName(i.op1) << "(%rip)\n";
            } else if (dest.type == VarType::VAR_INTEGER && src.type == VarType::VAR_STRING &&
                       src.var_value.buffer_size && std::any_of(inc.begin(), inc.end(), [&](const Instruction &ins) {
                           return ins.instruction == STRING_PRINT && ins.op1.op == i.op2.op;
                       })) {
                // Pascal carries formatted buffer addresses in integer slots.
                out << "\tleaq " << getMangledName(i.op2) << "(%rip), %rax\n";
                sysv_emitStoreVar(out, "%rax", i.op1);
            } else if (dest.type == VarType::VAR_INTEGER && src.type == VarType::VAR_STRING) {
                out << "\tleaq " << getMangledName(i.op2) << "(%rip), %rdi\n";
                out << "\tmovq %rsp, %rbx\n";
                out << "\tandq $-16, %rsp\n";
                out << "\tcall " << getPlatformSymbolName("atol") << "\n";
                out << "\tmovq %rbx, %rsp\n";
                sysv_emitStoreVar(out, "%rax", i.op1);
            } else if (dest.type == VarType::VAR_BYTE && src.type != VarType::VAR_BYTE) {
                if (src.type == VarType::VAR_FLOAT) {
                    out << "\tmovsd " << getMangledName(i.op2) << "(%rip), %xmm0\n";
                    out << "\tcvttsd2si %xmm0, %rax\n";
                    out << "\tmovb %al, " << getMangledName(i.op1) << "(%rip)\n";
                } else {
                    sysv_emitLoadVar(out, "%rax", i.op2);
                    out << "\tmovb %al, " << getMangledName(i.op1) << "(%rip)\n";
                }
            } else if (dest.type != VarType::VAR_BYTE && src.type == VarType::VAR_BYTE) {
                out << "\tmovzbq " << getMangledName(i.op2) << "(%rip), %rax\n";
                if (dest.type == VarType::VAR_FLOAT) {
                    out << "\tcvtsi2sd %rax, %xmm0\n";
                    out << "\tmovsd %xmm0, " << getMangledName(i.op1) << "(%rip)\n";
                } else {
                    sysv_emitStoreVar(out, "%rax", i.op1);
                }
            } else {
                switch (dest.type) {
                case VarType::VAR_INTEGER:
                case VarType::VAR_POINTER:
                case VarType::VAR_EXTERN:
                    {
                        auto src_it = sysv_reg_vars.find(i.op2.op);
                        auto dst_it = sysv_reg_vars.find(i.op1.op);
                        if (src_it != sysv_reg_vars.end()) {
                            sysv_emitStoreVar(out, src_it->second, i.op1);
                        } else if (dst_it != sysv_reg_vars.end()) {
                            sysv_emitLoadVar(out, dst_it->second, i.op2);
                        } else {
                            sysv_emitLoadVar(out, "%rax", i.op2);
                            sysv_emitStoreVar(out, "%rax", i.op1);
                        }
                    }
                    break;
                case VarType::VAR_BYTE:
                    out << "\tmovb " << getMangledName(i.op2) << "(%rip), %al\n";
                    out << "\tmovb %al, " << getMangledName(i.op1) << "(%rip)\n";
                    break;
                case VarType::VAR_STRING:
                    out << "\tleaq " << getMangledName(i.op2) << "(%rip), %rax\n";
                    out << "\tmovq %rax, " << getMangledName(i.op1) << "(%rip)\n";
                    break;
                default:
                    throw mx::Exception("MOV: unsupported destination type");
                }
            }
        } else {
            if (i.op2.type == OperandType::OP_CONSTANT) {
                if (dest.type == VarType::VAR_FLOAT) {
                    double val = std::stod(i.op2.op);
                    uint64_t bits;
                    std::memcpy(&bits, &val, sizeof(bits));
                    out << "\tmovq $" << bits << ", %rax\n";
                    out << "\tmovq %rax, " << getMangledName(i.op1) << "(%rip)\n";
                } else if (dest.type == VarType::VAR_BYTE) {
                    out << "\tmovb $" << i.op2.op << ", " << getMangledName(i.op1) << "(%rip)\n";
                } else {
                    sysv_emitStoreVarImm(out, i.op2.op, i.op1);
                }
            } else {
                throw mx::Exception("MOV: unsupported source operand type");
            }
        }
    }

    void Program::gen_arth(std::ostream &out, std::string arth, const Instruction &i) {
        // Integer multiplication uses the x86 `imul` mnemonic, while the
        // scalar floating-point instruction is `mulsd`.  Keep these names
        // separate: reusing the integer mnemonic for the floating-point path
        // emitted invalid instructions such as `imulsd` on Linux.
        const std::string integer_op = (arth == "mul") ? "imul" : arth;
        const std::string float_op = arth;
        auto emitIntegerOp = [&](const Operand &lhs, const Operand &rhs, const Operand &dest) {
            const bool immediate = rhs.type == OperandType::OP_CONSTANT && sysv_immediate(rhs.op);
            if (immediate && integer_op != "imul" && lhs.op == dest.op && isVariable(lhs.op)) {
                auto ra = sysv_reg_vars.find(lhs.op);
                if (ra != sysv_reg_vars.end()) {
                    out << "\t" << integer_op << "q $" << rhs.op << ", " << ra->second << "\n";
                } else {
                    out << "\t" << integer_op << "q $" << rhs.op << ", " << getPlatformSymbolName(getMangledName(lhs)) << "(%rip)\n";
                }
                return;
            }
            const auto dst = sysv_reg_vars.find(dest.op);
            const auto src = sysv_reg_vars.find(rhs.op);
            // SUB d, a, d must still read the old d after loading a.
            const bool overlaps = rhs.op == dest.op && lhs.op != dest.op;
            const std::string reg = dst != sysv_reg_vars.end() && !overlaps ? dst->second : "%r10";
            generateLoadVar(out, VarType::VAR_INTEGER, reg, lhs);
            if (immediate) {
                out << "\t" << integer_op << "q $" << rhs.op << ", " << reg << "\n";
            } else if (src != sysv_reg_vars.end()) {
                out << "\t" << integer_op << "q " << src->second << ", " << reg << "\n";
            } else {
                generateLoadVar(out, VarType::VAR_INTEGER, "%r11", rhs);
                out << "\t" << integer_op << "q %r11, " << reg << "\n";
            }
            sysv_emitStoreVar(out, reg, dest);
        };

        if (i.op3.op.empty()) {
            if (!isVariable(i.op1.op)) {
                throw mx::Exception("First argument of arithmetic must be a variable: " + i.op1.op);
            }
            Variable &v = getVariable(i.op1.op);

            if (v.type == VarType::VAR_INTEGER || v.type == VarType::VAR_POINTER) {
                emitIntegerOp(i.op1, i.op2, i.op1);
            } else if (v.type == VarType::VAR_FLOAT) {
                generateLoadVar(out, VarType::VAR_FLOAT, "%xmm0", i.op1);
                generateLoadVar(out, VarType::VAR_FLOAT, "%xmm1", i.op2);
                out << "\t" << float_op << "sd %xmm1, %xmm0\n";
                out << "\tmovsd %xmm0, " << getPlatformSymbolName(getMangledName(i.op1)) << "(%rip)\n";
            } else {
                throw mx::Exception("Unsupported variable type for arithmetic");
            }
        } else {
            if (!isVariable(i.op1.op)) {
                throw mx::Exception("First argument of arithmetic must be a variable: " + i.op1.op);
            }
            Variable &v = getVariable(i.op1.op);

            if (v.type == VarType::VAR_INTEGER || v.type == VarType::VAR_POINTER) {
                emitIntegerOp(i.op2, i.op3, i.op1);
            } else if (v.type == VarType::VAR_FLOAT) {
                generateLoadVar(out, VarType::VAR_FLOAT, "%xmm0", i.op2);
                generateLoadVar(out, VarType::VAR_FLOAT, "%xmm1", i.op3);
                out << "\t" << float_op << "sd %xmm1, %xmm0\n";
                out << "\tmovsd %xmm0, " << getPlatformSymbolName(getMangledName(i.op1)) << "(%rip)\n";
            } else {
                throw mx::Exception("Unsupported variable type for arithmetic");
            }
        }
    }

    void Program::gen_exit(std::ostream &out, const Instruction &i) {
        bool uses_std_module = false;
        const auto &imports = base ? base->external : external;
        for (const auto &e : imports) {
            if (e.mod == "std") {
                uses_std_module = true;
                break;
            }
        }
        if (uses_std_module) {
            out << "\tmovq %rsp, %rbx\n";
            out << "\tandq $-16, %rsp\n";
            out << "\tcall " << getPlatformSymbolName("free_program_args") << "\n";
            out << "\tmovq %rbx, %rsp\n";
        }

        if (!i.op1.op.empty()) {
            std::vector<Operand> opz;
            opz.push_back(i.op1);
            generateFunctionCall(out, "exit", opz);
        } else {
            throw mx::Exception("exit requires argument.\n");
        }
    }
} // namespace mxvm
