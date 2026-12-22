/**
 * @file icode_gen_arm64.cpp
 * @brief Darwin AArch64 native code generator.
 *
 * This backend deliberately uses the Darwin AArch64 calling convention:
 * x0-x7 carry integer/pointer arguments, x29/x30 are the frame/link pair,
 * and symbols use the leading underscore required by the Mach-O assembler.
 */
#include "mxvm/icode.hpp"

#include <cstdint>
#include <cstring>
#include <iomanip>
#include <limits>
#include <sstream>
#include <utility>

namespace mxvm {
namespace {

// MXVK uses C int and float results, whereas MXVM stores integers and
// reals in 64 bits. Keep these rules in sync with the x64 backends.
bool mxvk_float_return(const std::string &name) {
    return name == "mxvk_mouse_x" || name == "mxvk_mouse_y" ||
           name == "mxvk_mouse_wheel_y";
}

bool mxvk_int_return(const std::string &name) {
    return name.rfind("mxvk_", 0) == 0 &&
           name != "mxvk_ticks" && name != "mxvk_pixel" &&
           name != "mxvk_capture_get" && name != "mxvk_console_line" &&
           name != "mxvk_close" && name != "mxvk_delay" &&
           name != "mxvk_gamepad_close" && !mxvk_float_return(name);
}

bool mxvk_float_argument(const std::string &name, size_t index) {
    if (name == "mxvk_camera") return index < 9;
    if (name == "mxvk_model_params" || name == "mxvk_sprite_params")
        return index >= 1 && index <= 4;
    if (name == "mxvk_model_draw") return index >= 1 && index <= 7;
    if (name == "mxvk_sprite_rotate") return index >= 3 && index <= 5;
    if (name == "mxvk_video_shader_frame") return index >= 1 && index <= 3;
    if (name == "mxvk_sprite3d_draw") return index >= 1 && index <= 6;
    if (name == "mxvk_console_background_draw") return index == 1;
    if (name == "mxvk_post_params") return index < 4;
    if (name == "mxvk_record_start" || name == "mxvk_record_start_options")
        return index == 1;
    return false;
}

void emit_call_result(std::ostream &out, const std::string &name) {
    if (mxvk_float_return(name))
        out << "\tfcvt d0, s0\n";
    else if (mxvk_int_return(name))
        out << "\tsxtw x0, w0\n";
}

std::string arm_symbol(Program &program, const Operand &operand) {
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
    if (value >= -4095 && value <= 4095) {
        out << "\tmov " << reg << ", #" << value << "\n";
        return;
    }
    out << "\tmovz " << reg << ", #" << (bits & 0xffffu) << "\n";
    for (unsigned shift = 16; shift < 64; shift += 16) {
        const uint64_t part = (bits >> shift) & 0xffffu;
        if (part != 0)
            out << "\tmovk " << reg << ", #" << part << ", lsl #" << shift << "\n";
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
    emit_address(out, "x16", arm_symbol(program, operand));
    out << "\tldr " << reg << ", [x16]\n";
}

void emit_float_store(Program &program, std::ostream &out, const std::string &reg, const Operand &operand) {
    if (!program.isVariable(operand.op))
        throw mx::Exception("ARM64: floating-point destination must be a variable");
    emit_address(out, "x16", arm_symbol(program, operand));
    out << "\tstr " << reg << ", [x16]\n";
}

void emit_mxvk_float_argument(Program &program, std::ostream &out, size_t reg, const Operand &operand) {
    const std::string n = std::to_string(reg);
    if (!program.isVariable(operand.op) || program.getVariable(operand.op).type == VarType::VAR_FLOAT) {
        emit_float_load(program, out, "d" + n, operand);
    } else {
        emit_load(program, out, "x17", operand);
        out << "\tscvtf d" << n << ", x17\n";
    }
    out << "\tfcvt s" << n << ", d" << n << "\n";
}

unsigned stride_shift(const Operand &operand) {
    const auto stride = std::stoll(operand.op, nullptr, 0);
    if (stride == 1) return 0;
    if (stride == 2) return 1;
    if (stride == 4) return 2;
    if (stride == 8) return 3;
    return 99;
}

void emit_prologue(std::ostream &out) {
    out << "\tstp x29, x30, [sp, #-32]!\n\tmov x29, sp\n\tstr x19, [sp, #16]\n";
}

void emit_epilogue(std::ostream &out) {
    out << "\tldr x19, [sp, #16]\n\tldp x29, x30, [sp], #32\n\tret\n";
}

} // namespace

void Program::arm64_generateCode(const Platform &, bool, std::ostream &out) {
    add_standard();
    bool uses_std_module = false;
    for (const auto &ext : external)
        uses_std_module |= ext.module && ext.mod == "std";

    out << ".section __DATA, __data\n";
    for (const auto &[name, variable] : vars) {
        const std::string symbol = getPlatformSymbolName(getMangledName(name));
        if (object && (variable.type == VarType::VAR_INTEGER || variable.type == VarType::VAR_EXTERN ||
                       variable.type == VarType::VAR_BYTE || variable.type == VarType::VAR_FLOAT ||
                       variable.type == VarType::VAR_POINTER || variable.type == VarType::VAR_STRING))
            out << "\t.globl " << symbol << "\n";
        switch (variable.type) {
        case VarType::VAR_INTEGER:
        case VarType::VAR_EXTERN:
            out << symbol << ": .quad " << variable.var_value.int_value << "\n";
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

    out << ".section __DATA,__bss\n";
    for (const auto &[name, variable] : vars) {
        const std::string symbol = getPlatformSymbolName(getMangledName(name));
        if (variable.type == VarType::VAR_POINTER)
            out << "\t.comm " << symbol << ", 8\n";
        else if (variable.type == VarType::VAR_STRING && variable.var_value.buffer_size > 0)
            out << "\t.comm " << symbol << ", " << variable.var_value.buffer_size << "\n";
    }

    out << ".section __TEXT,__text\n";
    for (const auto &ext : external)
        out << "\t.extern " << getPlatformSymbolName(ext.module ? ext.name : ext.mod + "_" + ext.name) << "\n";

    if (!object) {
        out << "\t.globl _main\n_main:\n";
        emit_prologue(out);
        if (uses_std_module)
            out << "\tbl _set_program_args\n";
    }

    bool done_found = false;
    for (size_t pc = 0; pc < inc.size(); ++pc) {
        const Instruction &instruction = inc[pc];
        for (const auto &[label, info] : labels) {
            if (info.first != static_cast<uint64_t>(pc))
                continue;
            if (info.second) {
                out << "\t.globl " << getPlatformSymbolName(name + "_" + label) << "\n"
                    << getPlatformSymbolName(name + "_" + label) << ":\n";
                emit_prologue(out);
            } else {
                out << "." << label << ":\n";
            }
        }

        switch (instruction.instruction) {
        case MOV:
            if (!isVariable(instruction.op1.op))
                throw mx::Exception("ARM64: MOV destination must be a variable");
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
            emit_store(*this, out, "x0", instruction.op1);
            break;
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
                emit_load(*this, out, "x1", rhs);
                const char *op = instruction.instruction == ADD ? "add" : instruction.instruction == SUB ? "sub" :
                                 instruction.instruction == MUL ? "mul" : instruction.instruction == AND ? "and" :
                                 instruction.instruction == OR ? "orr" : "eor";
                out << "\t" << op << " x0, x0, x1\n";
                emit_store(*this, out, "x0", dst);
            }
            break;
        }
        case NEG:
            emit_load(*this, out, "x0", instruction.op1);
            out << "\tneg x0, x0\n";
            emit_store(*this, out, "x0", instruction.op1);
            break;
        case NOT:
            emit_load(*this, out, "x0", instruction.op1);
            out << "\tcmp x0, #0\n\tcset x0, eq\n";
            emit_store(*this, out, "x0", instruction.op1);
            break;
        case PRINT:
        case STRING_PRINT: {
            std::vector<Operand> args;
            if (!instruction.op2.op.empty()) args.push_back(instruction.op2);
            if (!instruction.op3.op.empty()) args.push_back(instruction.op3);
            for (const Operand &arg : instruction.vop) if (!arg.op.empty()) args.push_back(arg);
            // Darwin ARM64 passes variadic arguments on the stack.
            const size_t stack_bytes = (args.size() * 8 + 15) & ~size_t(15);
            if (stack_bytes != 0) {
                emit_imm(out, "x16", std::to_string(stack_bytes));
                out << "\tsub sp, sp, x16\n";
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
            emit_load(*this, out, "x0", instruction.op1, true);
            out << "\tbl _printf\n";
            if (stack_bytes != 0) {
                emit_imm(out, "x16", std::to_string(stack_bytes));
                out << "\tadd sp, sp, x16\n";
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
                emit_store(*this, out, "x0", instruction.op1);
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
                emit_load(*this, out, "x1", instruction.op2);
                out << "\tcmp x0, x1\n";
                // Keep the x86 parity-flag equivalent in x19 for JP/JNP.
                // ARM has no parity flag, so calculate parity of the low byte
                // of the subtraction result explicitly.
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
        case CALL:
            if (!isFunctionValid(instruction.op1.op))
                throw mx::Exception("ARM64: function not found: " + instruction.op1.op);
            out << "\tbl " << getPlatformSymbolName(getMangledName(instruction.op1)) << "\n";
            emit_call_result(out, instruction.op1.op);
            if (isVariable("rax")) {
                Operand result;
                result.op = "rax";
                if (getVariable("rax").type == VarType::VAR_FLOAT) {
                    emit_float_store(*this, out, "d0", result);
                } else {
                    emit_store(*this, out, "x0", result);
                }
            }
            break;
        case INVOKE: {
            if (instruction.op1.op.empty())
                throw mx::Exception("ARM64: invoke requires a function name");
            std::vector<Operand> args;
            if (!instruction.op2.op.empty()) args.push_back(instruction.op2);
            if (!instruction.op3.op.empty()) args.push_back(instruction.op3);
            for (const Operand &arg : instruction.vop) if (!arg.op.empty()) args.push_back(arg);
            std::vector<std::pair<Operand, bool>> stack_args;
            size_t integer_register = 0;
            size_t float_register = 0;
            for (size_t index = 0; index < args.size(); ++index) {
                const Operand &arg = args[index];
                const bool single = mxvk_float_argument(instruction.op1.op, index);
                if (single || (isVariable(arg.op) && getVariable(arg.op).type == VarType::VAR_FLOAT)) {
                    if (float_register < 8) {
                        if (single) {
                            emit_mxvk_float_argument(*this, out, float_register++, arg);
                        } else {
                            emit_float_load(*this, out, "d" + std::to_string(float_register++), arg);
                        }
                    } else {
                        stack_args.emplace_back(arg, single);
                    }
                } else if (integer_register < 8) {
                    emit_load(*this, out, "x" + std::to_string(integer_register++), arg);
                } else {
                    stack_args.emplace_back(arg, false);
                }
            }
            const size_t stack_bytes = (stack_args.size() * 8 + 15) & ~size_t(15);
            if (stack_bytes != 0) {
                emit_imm(out, "x16", std::to_string(stack_bytes));
                out << "\tsub sp, sp, x16\n";
                for (size_t i = 0; i < stack_args.size(); ++i) {
                    if (stack_args[i].second) {
                        emit_mxvk_float_argument(*this, out, 16, stack_args[i].first);
                        out << "\tstr s16, [sp, #" << i * 8 << "]\n";
                    } else {
                        emit_load(*this, out, "x17", stack_args[i].first);
                        out << "\tstr x17, [sp, #" << i * 8 << "]\n";
                    }
                }
            }
            out << "\tbl " << getPlatformSymbolName(instruction.op1.op) << "\n";
            emit_call_result(out, instruction.op1.op);
            if (stack_bytes != 0) {
                emit_imm(out, "x16", std::to_string(stack_bytes));
                out << "\tadd sp, sp, x16\n";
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
            emit_store(*this, out, "x0", instruction.op1);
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
                emit_store(*this, out, "w0", instruction.op1);
            else
                emit_store(*this, out, "x0", instruction.op1);
            break;
        case RET:
            if (isVariable("rax")) {
                Operand result;
                result.op = "rax";
                if (getVariable("rax").type == VarType::VAR_FLOAT)
                    emit_float_load(*this, out, "d0", result);
                else
                    emit_load(*this, out, "x0", result);
            }
            emit_epilogue(out);
            break;
        case DONE:
            if (!object && uses_std_module)
                out << "\tbl _free_program_args\n";
            out << "\tmov x0, #0\n";
            done_found = true;
            emit_epilogue(out);
            break;
        case EXIT:
            if (!object && uses_std_module) {
                emit_load(*this, out, "x19", instruction.op1);
                out << "\tbl _free_program_args\n\tmov x0, x19\n";
            } else {
                emit_load(*this, out, "x0", instruction.op1);
            }
            out << "\tbl _exit\n";
            break;
        case ALLOC:
            if (!isVariable(instruction.op1.op) || getVariable(instruction.op1.op).type != VarType::VAR_POINTER)
                throw mx::Exception("ARM64: alloc destination must be a pointer variable");
            if (!instruction.op3.op.empty()) emit_load(*this, out, "x0", instruction.op3);
            else emit_imm(out, "x0", "1");
            if (!instruction.op2.op.empty()) emit_load(*this, out, "x1", instruction.op2);
            else emit_imm(out, "x1", "8");
            out << "\tbl _calloc\n";
            emit_store(*this, out, "x0", instruction.op1);
            break;
        case REALLOC: {
            if (!isVariable(instruction.op1.op) || getVariable(instruction.op1.op).type != VarType::VAR_POINTER)
                throw mx::Exception("ARM64: realloc destination must be a pointer variable");
            emit_load(*this, out, "x0", instruction.op1);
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
            out << "\tb " << done << "\n" << zero << ":\n\tbl _free\n";
            emit_store(*this, out, "xzr", instruction.op1);
            out << done << ":\n";
            break;
        }
        case FREE:
            if (!isVariable(instruction.op1.op) || getVariable(instruction.op1.op).type != VarType::VAR_POINTER)
                throw mx::Exception("ARM64: free requires a pointer variable");
            emit_load(*this, out, "x0", instruction.op1);
            out << "\tcbz x0, .arm64_free_done_" << pc << "\n\tbl _free\n.arm64_free_done_" << pc << ":\n";
            emit_store(*this, out, "xzr", instruction.op1);
            break;
        case LOAD: {
            if (!isVariable(instruction.op1.op) || !isVariable(instruction.op2.op))
                throw mx::Exception("ARM64: load requires destination and pointer operands");
            if (getVariable(instruction.op2.op).type == VarType::VAR_STRING)
                emit_load(*this, out, "x0", instruction.op2, true);
            else
                emit_load(*this, out, "x0", instruction.op2);
            if (!instruction.op3.op.empty()) emit_load(*this, out, "x1", instruction.op3);
            else emit_imm(out, "x1", "0");
            const Operand *stride = instruction.vop.empty() || instruction.vop[0].op.empty() ? nullptr : &instruction.vop[0];
            if (stride == nullptr) out << "\tadd x0, x0, x1, lsl #3\n";
            else if (!isVariable(stride->op) && stride_shift(*stride) != 99) out << "\tadd x0, x0, x1, lsl #" << stride_shift(*stride) << "\n";
            else { emit_load(*this, out, "x2", *stride); out << "\tmul x1, x1, x2\n\tadd x0, x0, x1\n"; }
            if (getVariable(instruction.op1.op).type == VarType::VAR_FLOAT) {
                out << "\tldr d0, [x0]\n";
                emit_float_store(*this, out, "d0", instruction.op1);
            } else {
                if (getVariable(instruction.op1.op).type == VarType::VAR_BYTE) out << "\tldrb w2, [x0]\n";
                else out << "\tldr x2, [x0]\n";
                emit_store(*this, out, "x2", instruction.op1);
            }
            break;
        }
        case STORE: {
            if (!isVariable(instruction.op2.op))
                throw mx::Exception("ARM64: store requires a pointer destination");
            if (getVariable(instruction.op2.op).type == VarType::VAR_STRING)
                emit_load(*this, out, "x0", instruction.op2, true);
            else emit_load(*this, out, "x0", instruction.op2);
            if (!instruction.op3.op.empty()) emit_load(*this, out, "x1", instruction.op3);
            else emit_imm(out, "x1", "0");
            const Operand *stride = instruction.vop.empty() || instruction.vop[0].op.empty() ? nullptr : &instruction.vop[0];
            if (stride == nullptr) out << "\tadd x0, x0, x1, lsl #3\n";
            else if (!isVariable(stride->op) && stride_shift(*stride) != 99) out << "\tadd x0, x0, x1, lsl #" << stride_shift(*stride) << "\n";
            else { emit_load(*this, out, "x3", *stride); out << "\tmul x1, x1, x3\n\tadd x0, x0, x1\n"; }
            if (isVariable(instruction.op1.op) && getVariable(instruction.op1.op).type == VarType::VAR_FLOAT) {
                emit_float_load(*this, out, "d0", instruction.op1);
                out << "\tstr d0, [x0]\n";
            } else {
                if (isVariable(instruction.op1.op) && getVariable(instruction.op1.op).type == VarType::VAR_STRING)
                    emit_load(*this, out, "x2", instruction.op1, true);
                else emit_load(*this, out, "x2", instruction.op1);
                if (isVariable(instruction.op1.op) && getVariable(instruction.op1.op).type == VarType::VAR_BYTE)
                    out << "\tstrb w2, [x0]\n";
                else out << "\tstr x2, [x0]\n";
            }
            break;
        }
        case PUSH:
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
            if (getVariable(instruction.op1.op).type == VarType::VAR_FLOAT) {
                out << "\tldr d0, [sp], #16\n";
                emit_float_store(*this, out, "d0", instruction.op1);
            } else {
                out << "\tldr x0, [sp], #16\n";
                emit_store(*this, out, "x0", instruction.op1);
            }
            break;
        case STACK_LOAD:
            if (!isVariable(instruction.op1.op)) throw mx::Exception("ARM64: stack_load destination must be a variable");
            emit_load(*this, out, "x0", instruction.op2);
            out << "\tlsl x0, x0, #1\n\tldr x1, [sp, x0, lsl #3]\n";
            if (getVariable(instruction.op1.op).type == VarType::VAR_FLOAT) {
                out << "\tfmov d0, x1\n";
                emit_float_store(*this, out, "d0", instruction.op1);
            } else emit_store(*this, out, "x1", instruction.op1);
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
            emit_store(*this, out, "x0", instruction.op1);
            break;
        default:
            throw mx::Exception("ARM64: unsupported instruction " + std::to_string(static_cast<unsigned>(instruction.instruction)) +
                                "; use --target macos for the existing x86-64 backend");
        }
    }

    if (!object && !done_found)
        throw mx::Exception("Program missing done to signal completion.");
    std::cout << Col("MXVM: Compiled: ", mx::Color::BRIGHT_BLUE) << name << ".s"
              << Col(" platform: ", mx::Color::BRIGHT_CYAN) << "macOS ARM64\n";
}

} // namespace mxvm
