/**
 * @file icode_gen_c.cpp
 * @brief Portable C backend for the MXVM instruction stream.
 *
 * The generated program is a small, ordinary C dispatcher over the already
 * lowered MXVM IR.  Calls use the C ABI, so the existing static module
 * libraries (std, io, string, and sdl) can be linked without a second runtime.
 */
#include "mxvm/icode.hpp"

#include <cctype>
#include <iomanip>
#include <sstream>
#include <unordered_map>
#include <unordered_set>

namespace mxvm {
namespace {

std::string c_name(const std::string &name) {
    std::string result = "mxv_";
    for (char c : name)
        result += (std::isalnum(static_cast<unsigned char>(c)) || c == '_') ? c : '_';
    return result;
}

std::string c_string(const std::string &value) {
    std::ostringstream out;
    out << '"';
    for (unsigned char c : value) {
        switch (c) {
        case '\\': out << "\\\\"; break;
        case '"': out << "\\\""; break;
        case '\n': out << "\\n"; break;
        case '\r': out << "\\r"; break;
        case '\t': out << "\\t"; break;
        case '\0': out << "\\0"; break;
        default:
            if (c < 32 || c > 126)
                out << "\\x" << std::hex << std::setw(2) << std::setfill('0') << static_cast<int>(c) << std::dec;
            else
                out << static_cast<char>(c);
        }
    }
    out << '"';
    return out.str();
}

const char *c_type(VarType type) {
    switch (type) {
    case VarType::VAR_FLOAT: return "double";
    case VarType::VAR_STRING: return "char *";
    case VarType::VAR_POINTER:
    case VarType::VAR_EXTERN: return "void *";
    case VarType::VAR_BYTE: return "uint8_t";
    default: return "int64_t";
    }
}

// These functions use the C library's double-precision signatures.
const std::unordered_set<std::string> c_math_functions = {
    "fabs", "sqrt", "pow", "sin", "cos", "tan", "floor", "ceil",
    "exp", "exp2", "log", "log10", "log2", "fmod", "atan2", "asin",
    "acos", "atan", "sinh", "cosh", "tanh", "hypot", "round", "trunc"
};

struct NativeSignature {
    const char *module;
    const char *result;
    const char *parameters;
    const char *return_slot;
};

// Signatures of the native helpers used by the SDL rendering and input path.
const std::unordered_map<std::string, NativeSignature> native_signatures = {
    {"seed_random", {"io", "int64_t", "void", "i"}},
    {"inttostr", {"string", "char *", "int64_t", "p"}},
    {"init", {"sdl", "int64_t", "void", "i"}},
    {"quit", {"sdl", "void", "void", nullptr}},
    {"create_window", {"sdl", "int64_t", "const char *, int64_t, int64_t, int64_t, int64_t, int64_t", "i"}},
    {"create_renderer", {"sdl", "int64_t", "int64_t, int64_t, int64_t", "i"}},
    {"destroy_window", {"sdl", "void", "int64_t", nullptr}},
    {"destroy_renderer", {"sdl", "void", "int64_t", nullptr}},
    {"destroy_texture", {"sdl", "void", "int64_t", nullptr}},
    {"load_texture", {"sdl", "int64_t", "int64_t, const char *", "i"}},
    {"init_text", {"sdl", "int64_t", "void", "i"}},
    {"quit_text", {"sdl", "void", "void", nullptr}},
    {"load_font", {"sdl", "int64_t", "const char *, int64_t", "i"}},
    {"draw_text", {"sdl", "void", "int64_t, int64_t, const char *, int64_t, int64_t, int64_t, int64_t, int64_t, int64_t", nullptr}},
    {"set_draw_color", {"sdl", "void", "int64_t, int64_t, int64_t, int64_t, int64_t", nullptr}},
    {"fill_rect", {"sdl", "void", "int64_t, int64_t, int64_t, int64_t, int64_t", nullptr}},
    {"render_texture", {"sdl", "void", "int64_t, int64_t, int64_t, int64_t, int64_t, int64_t, int64_t, int64_t, int64_t, int64_t", nullptr}},
    {"clear", {"sdl", "void", "int64_t", nullptr}},
    {"present", {"sdl", "void", "int64_t", nullptr}},
    {"get_ticks", {"sdl", "int64_t", "void", "i"}},
    {"delay", {"sdl", "void", "int64_t", nullptr}},
    {"poll_event", {"sdl", "int64_t", "void", "i"}},
    {"get_event_type", {"sdl", "int64_t", "void", "i"}},
    {"get_key_code", {"sdl", "int64_t", "void", "i"}},
};

VarType operand_type(Program &program, const Operand &operand) {
    if (program.isVariable(operand.op))
        return program.getVariable(operand.op).type;
    return operand.type == OperandType::OP_CONSTANT ? VarType::VAR_INTEGER : VarType::VAR_POINTER;
}

std::string c_operand(Program &program, const Operand &operand, VarType expected = VarType::VAR_INTEGER) {
    if (operand.op.empty())
        return "0";
    if (program.isVariable(operand.op))
        return c_name(program.getMangledName(operand));
    if (expected == VarType::VAR_STRING || operand.op.front() == '"' || operand.op.front() == '\'')
        return operand.op.front() == '"' ? operand.op : c_string(operand.op);
    if (expected == VarType::VAR_FLOAT)
        return operand.op.find_first_of(".eE") == std::string::npos ? operand.op + ".0" : operand.op;
    if (expected == VarType::VAR_POINTER)
        return (operand.op == "null" || operand.op == "NULL") ? "NULL" : "(void *)(uintptr_t)" + operand.op;
    return operand.op;
}

std::vector<Operand> instruction_args(const Instruction &instruction) {
    std::vector<Operand> args;
    if (!instruction.op2.op.empty()) args.push_back(instruction.op2);
    if (!instruction.op3.op.empty()) args.push_back(instruction.op3);
    for (const auto &operand : instruction.vop)
        if (!operand.op.empty()) args.push_back(operand);
    return args;
}

} // namespace

void Program::generic_generateCode(bool obj, std::ostream &out) {
    bool uses_std_module = false;
    for (const auto &external_function : external)
        if (external_function.mod == "std") { uses_std_module = true; break; }
    out << "/* Generated by MXVM --target generic. */\n"
           "#include <stdint.h>\n#include <stddef.h>\n#include <stdio.h>\n"
           "#include <stdlib.h>\n#include <string.h>\n#include <math.h>\n\n";

    for (const auto &[name, variable] : vars) {
        const auto symbol = c_name(getMangledName(name));
        const auto storage = obj ? "" : "static ";
        if (variable.type == VarType::VAR_STRING && variable.var_value.buffer_size > 0)
            out << storage << "char " << symbol << "[" << variable.var_value.buffer_size << "] = "
                << c_string(variable.var_value.str_value) << ";\n";
        else if (variable.type == VarType::VAR_STRING)
            out << storage << "char *" << symbol << " = " << c_string(variable.var_value.str_value) << ";\n";
        else if (variable.type == VarType::VAR_FLOAT)
            out << storage << "double " << symbol << " = " << variable.var_value.float_value << ";\n";
        else if (variable.type == VarType::VAR_POINTER || variable.type == VarType::VAR_EXTERN)
            out << storage << "void *" << symbol << " = NULL;\n";
        else if (variable.type == VarType::VAR_BYTE)
            out << storage << "uint8_t " << symbol << " = " << variable.var_value.int_value << ";\n";
        else
            out << storage << "int64_t " << symbol << " = " << variable.var_value.int_value << ";\n";
    }

    const std::unordered_set<std::string> c_library_functions = {
        "exit", "atol", "atof", "malloc", "calloc", "realloc", "free", "printf",
        "strlen", "strcmp", "strncmp", "strncpy", "strncat", "snprintf", "strtod",
        "strtoll", "fopen", "fclose", "fread", "fwrite", "fseek", "ftell", "fgets",
        "rand", "srand", "time", "strdup", "memcpy", "memset", "strcspn",
        "abs",
        "toupper", "tolower", "isalpha", "isdigit", "isspace", "atoi", "system",
        "memcmp", "memmove", "fprintf", "feof", "ferror",
        "rewind", "clearerr", "fflush", "fgetc", "fputc", "remove", "rename",
        "perror", "puts", "putchar", "fputs"
    };
    std::unordered_set<std::string> declared_functions;
    std::unordered_map<std::string, const NativeSignature *> native_calls;
    for (const auto &external_function : external) {
        const auto &function = external_function.name;
        if (!declared_functions.insert(function).second)
            continue;
        if (external_function.module &&
            (c_library_functions.contains(function) || c_math_functions.contains(function) ||
             (external_function.mod == "std" &&
              (function == "set_program_args" || function == "free_program_args"))))
            continue;
        const auto symbol = external_function.module
            ? function
            : c_name(external_function.mod + "." + function);
        const auto signature = native_signatures.find(function);
        if (external_function.module && signature != native_signatures.end() &&
            external_function.mod == signature->second.module) {
            const auto &native = signature->second;
            native_calls.emplace(function, &native);
            out << "extern " << native.result << " " << symbol << "(" << native.parameters << ");\n";
        } else {
            out << "extern void " << symbol << "(void);\n";
        }
    }
    if (uses_std_module) {
        out << "extern void set_program_args(int, const char **);\n";
        out << "extern void free_program_args(void);\n";
    }

    if (!obj) {
        for (const auto &external_function : external) {
            if (external_function.module)
                continue;
            auto object = object_map.find(external_function.mod);
            if (object == object_map.end() || object->second == nullptr)
                continue;
            auto variable = object->second->vars.find(external_function.name);
            if (variable != object->second->vars.end())
                out << "extern " << c_type(variable->second.type) << " " << c_name(external_function.mod + "." + external_function.name) << ";\n";
        }
    }

    out << "\nstatic int64_t mxv_rax_i; static double mxv_rax_f; static void *mxv_rax_p;\n"
           "typedef union { int64_t i; double f; void *p; } mxv_stack_value;\n"
           "static mxv_stack_value mxv_stack[4096]; static size_t mxv_sp;\n"
           "static size_t mxv_calls[1024]; static size_t mxv_cp; static size_t mxv_start_pc;\n\n";

    if (!obj)
        out << "int main(int mxv_argc, char **mxv_argv) {\n";
    else
        out << "void " << c_name(name) << "_entry(void) {\n";
    out << "size_t mxv_pc = mxv_start_pc; int mxv_running = 1; int mxv_exit = 0;\n"
           "int mxv_zero = 0, mxv_less = 0, mxv_greater = 0;\n";
    if (uses_std_module && !obj)
        out << "set_program_args(mxv_argc, (const char **)mxv_argv);\n";
    out << "while (mxv_running) { switch (mxv_pc) {\n";

    std::unordered_map<std::string, size_t> label_targets;
    for (const auto &[label, location] : labels)
        label_targets[label] = static_cast<size_t>(location.first);

    auto jump = [&](const Instruction &instruction, const char *condition) {
        const auto it = label_targets.find(instruction.op1.op);
        if (it == label_targets.end())
            throw mx::Exception("C backend: unknown jump label: " + instruction.op1.op);
        out << "if (" << condition << ") { mxv_pc = " << it->second << "; continue; }\n";
        if (instruction.instruction != JMP)
            out << "mxv_pc++; break;\n";
    };

    for (size_t index = 0; index < inc.size(); ++index) {
        const auto &instruction = inc[index];
        out << "case " << index << ": {\n";
        const auto dst = [&] { return c_name(getMangledName(instruction.op1)); };
        const auto value = [&](const Operand &operand, VarType type = VarType::VAR_INTEGER) {
            return c_operand(*this, operand, type);
        };
        switch (instruction.instruction) {
        case MOV: {
            const auto type = getVariable(instruction.op1.op).type;
            const auto &destination = getVariable(instruction.op1.op);
            if (type == VarType::VAR_STRING && destination.var_value.buffer_size > 0)
                out << "strncpy(" << dst() << ", " << value(instruction.op2, type) << ", " << destination.var_value.buffer_size - 1
                    << "); " << dst() << "[" << destination.var_value.buffer_size - 1 << "] = 0;\n";
            else
                out << dst() << " = (" << c_type(type) << ")" << value(instruction.op2, type) << ";\n";
            break;
        }
        case ADD: case SUB: case MUL: case DIV: case MOD: {
            const auto type = getVariable(instruction.op1.op).type;
            const bool pointer_math = type == VarType::VAR_POINTER || type == VarType::VAR_EXTERN;
            const auto lhs = instruction.op3.op.empty() ? value(instruction.op1, type) : value(instruction.op2, type);
            const auto rhs = instruction.op3.op.empty() ? value(instruction.op2, type) : value(instruction.op3, type);
            const char *op = instruction.instruction == ADD ? "+" : instruction.instruction == SUB ? "-" :
                             instruction.instruction == MUL ? "*" : instruction.instruction == DIV ? "/" : "%";
            if (pointer_math)
                out << dst() << " = (void *)(uintptr_t)((uintptr_t)" << lhs << op << "(uintptr_t)" << rhs << ");\n";
            else
                out << dst() << " = (" << c_type(type) << ")((" << lhs << ")" << op << "(" << rhs << "));\n";
            break;
        }
        case AND: case OR: case XOR: {
            const char *op = instruction.instruction == AND ? "&" : instruction.instruction == OR ? "|" : "^";
            const auto lhs = instruction.op3.op.empty() ? value(instruction.op1) : value(instruction.op2);
            const auto rhs = instruction.op3.op.empty() ? value(instruction.op2) : value(instruction.op3);
            out << dst() << " = " << lhs << op << rhs << ";\n";
            break;
        }
        case NEG: out << dst() << " = -" << value(instruction.op1, getVariable(instruction.op1.op).type) << ";\n"; break;
        case NOT: out << dst() << " = !" << value(instruction.op1) << ";\n"; break;
        case CMP: case FCMP: {
            const auto type = (operand_type(*this, instruction.op1) == VarType::VAR_FLOAT || operand_type(*this, instruction.op2) == VarType::VAR_FLOAT) ? VarType::VAR_FLOAT : VarType::VAR_INTEGER;
            out << "mxv_zero = (" << value(instruction.op1, type) << " == " << value(instruction.op2, type) << ");\n"
                << "mxv_less = (" << value(instruction.op1, type) << " < " << value(instruction.op2, type) << ");\n"
                << "mxv_greater = (" << value(instruction.op1, type) << " > " << value(instruction.op2, type) << ");\n";
            break;
        }
        case JMP: jump(instruction, "1"); break;
        case JE: case JZ: jump(instruction, "mxv_zero"); break;
        case JNE: case JNZ: jump(instruction, "!mxv_zero"); break;
        case JL: case JB: jump(instruction, "mxv_less"); break;
        case JLE: case JBE: jump(instruction, "mxv_less || mxv_zero"); break;
        case JG: case JA: jump(instruction, "mxv_greater"); break;
        case JGE: case JAE: jump(instruction, "mxv_greater || mxv_zero"); break;
        case JC: jump(instruction, "0"); break;
        case JNC: jump(instruction, "1"); break;
        case JP: jump(instruction, "0"); break;
        case JNP: jump(instruction, "1"); break;
        case JO: jump(instruction, "0"); break;
        case JNO: jump(instruction, "1"); break;
        case JS: jump(instruction, "0"); break;
        case JNS: jump(instruction, "1"); break;
        case EXIT: out << "mxv_exit = (int)" << value(instruction.op1) << "; mxv_running = 0; break;\n"; break;
        case DONE: out << "mxv_running = 0; break;\n"; break;
        case RET: out << "if (mxv_cp == 0) { mxv_running = 0; break; } mxv_pc = mxv_calls[--mxv_cp]; continue;\n"; break;
        case CALL: {
            const auto it = label_targets.find(instruction.op1.op);
            if (it == label_targets.end()) {
                if (instruction.op1.op.find('.') == std::string::npos)
                    throw mx::Exception("C backend: unknown call label: " + instruction.op1.op);
                out << c_name(instruction.op1.op) << "();\n";
            } else {
                out << "mxv_calls[mxv_cp++] = " << index + 1 << "; mxv_pc = " << it->second << "; continue;\n";
            }
            break;
        }
        case ALLOC: {
            const auto element_size = instruction.op2.op.empty() ? "8" : value(instruction.op2);
            const auto count = instruction.op3.op.empty() ? "1" : value(instruction.op3);
            out << dst() << " = calloc((size_t)" << count << ", (size_t)" << element_size << ");\n";
            break;
        }
        case REALLOC: {
            const auto count = instruction.op3.op.empty() ? "1" : value(instruction.op3);
            out << dst() << " = realloc(" << value(instruction.op1, VarType::VAR_POINTER) << ", (size_t)(" << value(instruction.op2) << " * " << count << "));\n";
            break;
        }
        case FREE: out << "free(" << value(instruction.op1, VarType::VAR_POINTER) << ");\n"; break;
        case LOAD: {
            const auto index = instruction.op3.op.empty() ? "0" : value(instruction.op3);
            const auto stride = instruction.vop.empty() || instruction.vop.front().op.empty() ? "8" : value(instruction.vop.front());
            out << "memcpy(&" << dst() << ", (const unsigned char *)" << value(instruction.op2, VarType::VAR_POINTER)
                << " + (size_t)(" << index << ") * (size_t)(" << stride << "), sizeof(" << dst() << "));\n";
            break;
        }
        case STORE: {
            const auto source_type = operand_type(*this, instruction.op1);
            const auto index = instruction.op3.op.empty() ? "0" : value(instruction.op3);
            const auto stride = instruction.vop.empty() || instruction.vop.front().op.empty() ? "8" : value(instruction.vop.front());
            const auto temp = "mxv_store_temp";
            out << "{ " << c_type(source_type) << " " << temp << " = " << value(instruction.op1, source_type)
                << "; memcpy((unsigned char *)" << value(instruction.op2, VarType::VAR_POINTER)
                << " + (size_t)(" << index << ") * (size_t)(" << stride << "), &" << temp << ", sizeof(" << temp << ")); }\n";
            break;
        }
        case LEA: {
            const auto type = getVariable(instruction.op1.op).type;
            if (type == VarType::VAR_POINTER || type == VarType::VAR_EXTERN)
                out << dst() << " = (void *)&" << value(instruction.op2) << ";\n";
            else
                out << dst() << " = (" << c_type(type) << ")(uintptr_t)&" << value(instruction.op2) << ";\n";
            break;
        }
        case PUSH: {
            const auto type = operand_type(*this, instruction.op1);
            if (type == VarType::VAR_FLOAT) out << "mxv_stack[mxv_sp++].f = " << value(instruction.op1, type) << ";\n";
            else if (type == VarType::VAR_POINTER || type == VarType::VAR_EXTERN || type == VarType::VAR_STRING) out << "mxv_stack[mxv_sp++].p = (void *)" << value(instruction.op1, type) << ";\n";
            else out << "mxv_stack[mxv_sp++].i = " << value(instruction.op1, type) << ";\n";
            break;
        }
        case POP: {
            const auto type = getVariable(instruction.op1.op).type;
            if (type == VarType::VAR_FLOAT) out << dst() << " = mxv_stack[--mxv_sp].f;\n";
            else if (type == VarType::VAR_POINTER || type == VarType::VAR_EXTERN || type == VarType::VAR_STRING) out << dst() << " = (" << c_type(type) << ")mxv_stack[--mxv_sp].p;\n";
            else out << dst() << " = (" << c_type(type) << ")mxv_stack[--mxv_sp].i;\n";
            break;
        }
        case STACK_SUB: out << "mxv_sp += (size_t)" << value(instruction.op1) << ";\n"; break;
        case STACK_LOAD: {
            const auto type = getVariable(instruction.op1.op).type;
            const auto slot = "mxv_stack[(size_t)" + value(instruction.op2) + "]";
            if (type == VarType::VAR_FLOAT) out << dst() << " = " << slot << ".f;\n";
            else if (type == VarType::VAR_POINTER || type == VarType::VAR_EXTERN || type == VarType::VAR_STRING) out << dst() << " = (" << c_type(type) << ")" << slot << ".p;\n";
            else out << dst() << " = (" << c_type(type) << ")" << slot << ".i;\n";
            break;
        }
        case STACK_STORE: {
            const auto type = operand_type(*this, instruction.op1);
            const auto slot = "mxv_stack[(size_t)" + value(instruction.op2) + "]";
            if (type == VarType::VAR_FLOAT) out << slot << ".f = " << value(instruction.op1, type) << ";\n";
            else if (type == VarType::VAR_POINTER || type == VarType::VAR_EXTERN || type == VarType::VAR_STRING) out << slot << ".p = (void *)" << value(instruction.op1, type) << ";\n";
            else out << slot << ".i = " << value(instruction.op1, type) << ";\n";
            break;
        }
        case TO_INT:
            if (operand_type(*this, instruction.op2) == VarType::VAR_STRING)
                out << dst() << " = strtoll(" << value(instruction.op2, VarType::VAR_STRING) << ", NULL, 0);\n";
            else
                out << dst() << " = (int64_t)" << value(instruction.op2, VarType::VAR_FLOAT) << ";\n";
            break;
        case TO_FLOAT: {
            const auto type = getVariable(instruction.op1.op).type;
            if (type == VarType::VAR_POINTER || type == VarType::VAR_EXTERN)
                out << dst() << " = (void *)(uintptr_t)(double)" << value(instruction.op2) << ";\n";
            else
                if (operand_type(*this, instruction.op2) == VarType::VAR_STRING)
                    out << dst() << " = (" << c_type(type) << ")strtod(" << value(instruction.op2, VarType::VAR_STRING) << ", NULL);\n";
                else
                    out << dst() << " = (" << c_type(type) << ")(double)" << value(instruction.op2) << ";\n";
            break;
        }
        case GETLINE: {
            const auto &destination = getVariable(instruction.op1.op);
            out << "{ char mxv_line[4096]; if (fgets(mxv_line, sizeof(mxv_line), stdin)) { size_t mxv_k = 0; while (mxv_line[mxv_k] != 0 && mxv_line[mxv_k] != '\\n') ++mxv_k; mxv_line[mxv_k] = 0; ";
            if (destination.type == VarType::VAR_STRING && destination.var_value.buffer_size > 0)
                out << "strncpy(" << dst() << ", mxv_line, " << destination.var_value.buffer_size - 1 << "); " << dst() << "[" << destination.var_value.buffer_size - 1 << "] = 0;";
            else
                out << dst() << " = strdup(mxv_line);";
            out << " } }\n";
            break;
        }
        case PRINT: {
            out << "printf(" << value(instruction.op1, VarType::VAR_STRING);
            for (const auto &arg : instruction_args(instruction))
                out << ", " << value(arg, operand_type(*this, arg));
            out << ");\n";
            break;
        }
        case STRING_PRINT: {
            const auto dest = value(instruction.op1, VarType::VAR_STRING);
            const auto format = value(instruction.op2, VarType::VAR_STRING);
            const auto buffer_size = getVariable(instruction.op1.op).var_value.buffer_size;
            out << "snprintf(" << dest << ", " << (buffer_size ? std::to_string(buffer_size) : "4096") << ", " << format;
            if (!instruction.op3.op.empty()) out << ", " << value(instruction.op3, operand_type(*this, instruction.op3));
            for (const auto &operand : instruction.vop)
                if (!operand.op.empty()) out << ", " << value(operand, operand_type(*this, operand));
            out << ");\n";
            break;
        }
        case INVOKE: {
            const auto args = instruction_args(instruction);
            const auto &function = instruction.op1.op;
            const auto native = native_calls.find(function);
            const char *return_slot = nullptr;
            bool direct_call = true;
            if (native != native_calls.end())
                return_slot = native->second->return_slot;
            else if (c_math_functions.contains(function))
                return_slot = "f";
            else if (function == "rand" || function == "strlen")
                return_slot = "i";
            else if (function == "strncpy" || function == "strncat")
                return_slot = "p";
            else
                direct_call = false;
            if (direct_call) {
                if (return_slot)
                    out << "mxv_rax_" << return_slot << " = ";
                out << function << "(";
                for (size_t arg = 0; arg < args.size(); ++arg) {
                    if (arg)
                        out << ", ";
                    out << value(args[arg]);
                }
                out << ");\n";
                if (!return_slot)
                    out << "mxv_rax_i = 0;\n";
                break;
            }
            VarType ret = VarType::VAR_INTEGER;
            for (const auto &external_function : external)
                if (external_function.name == instruction.op1.op) { ret = external_function.ret_type; break; }
            // Module declarations historically omit return-type metadata for
            // several C helpers.  Keep pointer results in mxv_rax_p so the
            // following `return`/pointer use cannot reinterpret them as an
            // integer (notably string.inttostr on the SDL start-screen path).
            if (ret == VarType::VAR_INTEGER &&
                (instruction.op1.op == "inttostr" || instruction.op1.op == "strdup" ||
                 instruction.op1.op == "fopen" || instruction.op1.op == "fgets" ||
                 instruction.op1.op == "strncpy" || instruction.op1.op == "strncat" ||
                 instruction.op1.op == "realloc" || instruction.op1.op == "malloc" ||
                 instruction.op1.op == "getenv"))
                ret = VarType::VAR_POINTER;
            out << "mxv_rax_" << (ret == VarType::VAR_FLOAT ? "f" : ret == VarType::VAR_POINTER || ret == VarType::VAR_STRING ? "p" : "i")
                << " = ((" << c_type(ret) << " (*) (";
            for (size_t arg = 0; arg < args.size(); ++arg) { if (arg) out << ", "; out << c_type(operand_type(*this, args[arg])); }
            out << "))" << instruction.op1.op << ")(";
            for (size_t arg = 0; arg < args.size(); ++arg) { if (arg) out << ", "; out << value(args[arg], operand_type(*this, args[arg])); }
            out << ");\n";
            break;
        }
        case RETURN: {
            const auto type = getVariable(instruction.op1.op).type;
            out << dst() << " = mxv_rax_" << (type == VarType::VAR_FLOAT ? "f" : type == VarType::VAR_POINTER || type == VarType::VAR_STRING ? "p" : "i") << ";\n";
            break;
        }
        default:
            throw mx::Exception("C backend: unsupported instruction " + std::to_string(static_cast<unsigned>(instruction.instruction)));
        }
        if (instruction.instruction != JMP && instruction.instruction != JE && instruction.instruction != JNE && instruction.instruction != JL && instruction.instruction != JLE && instruction.instruction != JG && instruction.instruction != JGE && instruction.instruction != JZ && instruction.instruction != JNZ && instruction.instruction != JA && instruction.instruction != JB && instruction.instruction != JAE && instruction.instruction != JBE && instruction.instruction != JC && instruction.instruction != JNC && instruction.instruction != JP && instruction.instruction != JNP && instruction.instruction != JO && instruction.instruction != JNO && instruction.instruction != JS && instruction.instruction != JNS && !(instruction.instruction == CALL && label_targets.find(instruction.op1.op) != label_targets.end()) && instruction.instruction != RET)
            out << "mxv_pc++; break;\n";
        out << "}\n";
    }
    out << "default: mxv_running = 0; break; } }\n";
    if (!obj) {
        if (uses_std_module)
            out << "free_program_args();\n";
        out << "return mxv_exit;\n}\n";
    } else {
        out << "}\n";
        for (const auto &[label, location] : labels) {
            if (location.second)
                out << "void " << c_name(name + "." + label) << "(void) { mxv_start_pc = " << location.first
                    << "; mxv_sp = 0; mxv_cp = 0; " << c_name(name) << "_entry(); }\n";
        }
    }
}

} // namespace mxvm
