/**
 * @file icode_gen_c.cpp
 * @brief Portable C backend for the MXVM instruction stream.
 *
 * Straight-line instructions and branches use ordinary C control flow over
 * the lowered MXVM IR. Calls use the C ABI, so the existing static module
 * libraries (std, io, string, and sdl) can be linked without a second runtime.
 */
#include "mxvm/icode.hpp"
#include "../modules/mxvk/mxvk_api.h"

#include <algorithm>
#include <cctype>
#include <iomanip>
#include <set>
#include <sstream>
#include <type_traits>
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
    const char *link_name = nullptr;
};

template <typename T>
constexpr const char *mxvk_return_slot = std::is_floating_point_v<T> ? "f" : "i";

// Native helpers with fixed C ABI signatures.
const std::unordered_map<std::string, NativeSignature> native_signatures = {
    {"argc", {"std", "int", "void", "i"}},
    {"argv", {"std", "const char *", "int", "p"}},
    {"set_program_args", {"std", "void", "int, const char **", nullptr}},
    {"free_program_args", {"std", "void", "void", nullptr}},
    {"release", {"std", "void", "void *", nullptr}},
    {"float_to_int", {"std", "int64_t", "double", "i"}},
    {"int_to_float", {"std", "double", "int64_t", "f"}},
    {"fsize", {"io", "int64_t", "FILE *", "i"}},
    {"mxvm_fgets", {"io", "char *", "FILE *", "p"}},
    {"seed_random", {"io", "int64_t", "void", "i"}},
    {"rand_number", {"io", "int64_t", "int64_t", "i"}},
    {"strfind", {"string", "int64_t", "const char *, const char *, long", "i"}},
    {"substr", {"string", "int64_t", "char *, int64_t, const char *, int64_t, int64_t", "i"}},
    {"strat", {"string", "int64_t", "const char *, int64_t", "i"}},
    {"pos", {"string", "int64_t", "const char *, const char *", "i"}},
    {"inttostr", {"string", "char *", "int64_t", "p"}},
    {"copy", {"string", "char *", "const char *, int64_t, int64_t", "p"}},
    {"insert", {"string", "char *", "const char *, const char *, int64_t", "p"}},
    {"delete", {"string", "char *", "const char *, int64_t, int64_t", "p", "delete_str"}},
    {"delete_str", {"string", "char *", "const char *, int64_t, int64_t", "p"}},
    {"strtoint", {"string", "int64_t", "const char *", "i"}},
    {"init", {"sdl", "int64_t", "void", "i"}},
    {"quit", {"sdl", "void", "void", nullptr}},
    {"create_window", {"sdl", "int64_t", "const char *, int64_t, int64_t, int64_t, int64_t, int64_t", "i"}},
    {"set_window_title", {"sdl", "void", "int64_t, const char *", nullptr}},
    {"set_window_position", {"sdl", "void", "int64_t, int64_t, int64_t", nullptr}},
    {"get_window_size", {"sdl", "void", "int64_t, int64_t *, int64_t *", nullptr}},
    {"set_window_fullscreen", {"sdl", "void", "int64_t, int64_t", nullptr}},
    {"set_window_icon", {"sdl", "void", "uint64_t, const char *", nullptr}},
    {"create_renderer", {"sdl", "int64_t", "int64_t, int64_t, int64_t", "i"}},
    {"get_renderer_output_size", {"sdl", "void", "int64_t, int64_t *, int64_t *", nullptr}},
    {"destroy_window", {"sdl", "void", "int64_t", nullptr}},
    {"destroy_renderer", {"sdl", "void", "int64_t", nullptr}},
    {"destroy_texture", {"sdl", "void", "int64_t", nullptr}},
    {"load_texture", {"sdl", "int64_t", "int64_t, const char *", "i"}},
    {"load_texture_color_key", {"sdl", "int64_t", "int64_t, const char *", "i"}},
    {"load_texture_color_key_rgb", {"sdl", "int64_t", "int64_t, const char *, int64_t, int64_t, int64_t", "i"}},
    {"init_text", {"sdl", "int64_t", "void", "i"}},
    {"quit_text", {"sdl", "void", "void", nullptr}},
    {"load_font", {"sdl", "int64_t", "const char *, int64_t", "i"}},
    {"draw_text", {"sdl", "void", "int64_t, int64_t, const char *, int64_t, int64_t, int64_t, int64_t, int64_t, int64_t", nullptr}},
    {"set_draw_color", {"sdl", "void", "int64_t, int64_t, int64_t, int64_t, int64_t", nullptr}},
    {"draw_point", {"sdl", "void", "int64_t, int64_t, int64_t", nullptr}},
    {"draw_line", {"sdl", "void", "int64_t, int64_t, int64_t, int64_t, int64_t", nullptr}},
    {"draw_rect", {"sdl", "void", "int64_t, int64_t, int64_t, int64_t, int64_t", nullptr}},
    {"fill_rect", {"sdl", "void", "int64_t, int64_t, int64_t, int64_t, int64_t", nullptr}},
    {"render_texture", {"sdl", "void", "int64_t, int64_t, int64_t, int64_t, int64_t, int64_t, int64_t, int64_t, int64_t, int64_t", nullptr}},
    {"fill_noise_texture", {"sdl", "int64_t", "int64_t", "i"}},
    {"update_texture", {"sdl", "int64_t", "int64_t, const void *, int64_t", "i"}},
    {"lock_texture", {"sdl", "int64_t", "int64_t, void **, int64_t *", "i"}},
    {"unlock_texture", {"sdl", "void", "int64_t", nullptr}},
    {"create_render_target", {"sdl", "int64_t", "int64_t, int64_t, int64_t", "i"}},
    {"set_render_target", {"sdl", "void", "int64_t, int64_t", nullptr}},
    {"destroy_render_target", {"sdl", "void", "int64_t", nullptr}},
    {"present_scaled", {"sdl", "void", "int64_t, int64_t, int64_t, int64_t", nullptr}},
    {"present_stretched", {"sdl", "void", "int64_t, int64_t, int64_t, int64_t", nullptr}},
    {"clear", {"sdl", "void", "int64_t", nullptr}},
    {"present", {"sdl", "void", "int64_t", nullptr}},
    {"get_ticks", {"sdl", "int64_t", "void", "i"}},
    {"delay", {"sdl", "void", "int64_t", nullptr}},
    {"open_audio", {"sdl", "int64_t", "int64_t, int64_t, int64_t, int64_t", "i"}},
    {"close_audio", {"sdl", "void", "void", nullptr}},
    {"pause_audio", {"sdl", "void", "int64_t", nullptr}},
    {"load_wav", {"sdl", "int64_t", "const char *, int64_t *, int64_t *, int64_t *", "i"}},
    {"free_wav", {"sdl", "void", "int64_t", nullptr}},
    {"queue_audio", {"sdl", "int64_t", "const void *, int64_t", "i"}},
    {"get_queued_audio_size", {"sdl", "int64_t", "void", "i"}},
    {"clear_queued_audio", {"sdl", "void", "void", nullptr}},
    {"create_rgb_surface", {"sdl", "int64_t", "int64_t, int64_t, int64_t", "i"}},
    {"free_surface", {"sdl", "void", "int64_t", nullptr}},
    {"blit_surface", {"sdl", "int64_t", "int64_t, int64_t, int64_t, int64_t", "i"}},
    {"get_mouse_buttons", {"sdl", "int64_t", "void", "i"}},
    {"get_relative_mouse_x", {"sdl", "int64_t", "void", "i"}},
    {"get_relative_mouse_y", {"sdl", "int64_t", "void", "i"}},
    {"get_relative_mouse_buttons", {"sdl", "int64_t", "void", "i"}},
    {"get_num_keys", {"sdl", "int64_t", "void", "i"}},
    {"set_clipboard_text", {"sdl", "void", "const char *", nullptr}},
    {"get_clipboard_text", {"sdl", "const char *", "void", "p"}},
    {"show_cursor", {"sdl", "void", "int64_t", nullptr}},
    {"create_texture", {"sdl", "int64_t", "int64_t, int64_t, int64_t, int64_t, int64_t", "i"}},
    {"poll_event", {"sdl", "int64_t", "void", "i"}},
    {"get_event_type", {"sdl", "int64_t", "void", "i"}},
    {"get_key_code", {"sdl", "int64_t", "void", "i"}},
    {"get_mouse_button", {"sdl", "int64_t", "void", "i"}},
    {"get_mouse_x", {"sdl", "int64_t", "void", "i"}},
    {"get_mouse_y", {"sdl", "int64_t", "void", "i"}},
    {"get_mouse_state", {"sdl", "int64_t", "int64_t *, int64_t *", "i"}},
    {"get_relative_mouse_state", {"sdl", "int64_t", "int64_t *, int64_t *", "i"}},
    {"get_keyboard_state", {"sdl", "int64_t", "int64_t *", "i"}},
    {"is_key_pressed", {"sdl", "int64_t", "int64_t", "i"}},
#define MXVK_SIGNATURE(ret, name, args, call_args) {#name, {"mxvk", #ret, #args, mxvk_return_slot<ret>}},
    MXVK_API_RET(MXVK_SIGNATURE)
#undef MXVK_SIGNATURE
#define MXVK_SIGNATURE(name, args, call_args) {#name, {"mxvk", "void", #args, nullptr}},
    MXVK_API_VOID(MXVK_SIGNATURE)
#undef MXVK_SIGNATURE
    {"mxvk_console_line", {"mxvk", "char *", "void", "p"}},
    {"mxvk_console_text_equal", {"mxvk", "int", "const char *, const char *", "i"}},
};

// These declarations come from the standard C headers in the generated file.
const std::unordered_map<std::string, const char *> c_library_results = {
    {"exit", nullptr}, {"free", nullptr}, {"srand", nullptr},
    {"rewind", nullptr}, {"clearerr", nullptr}, {"perror", nullptr},
    {"atof", "f"}, {"strtod", "f"},
    {"malloc", "p"}, {"calloc", "p"}, {"realloc", "p"}, {"memcpy", "p"},
    {"memmove", "p"}, {"memset", "p"}, {"strncpy", "p"}, {"strncat", "p"},
    {"strdup", "p"}, {"fopen", "p"}, {"fgets", "p"}, {"getenv", "p"},
    {"abs", "i"}, {"atoi", "i"}, {"atol", "i"}, {"atoll", "i"}, {"llabs", "i"},
    {"strtoll", "i"}, {"rand", "i"}, {"time", "i"}, {"system", "i"},
    {"printf", "i"}, {"snprintf", "i"}, {"fprintf", "i"},
    {"strlen", "i"}, {"strcmp", "i"}, {"strncmp", "i"}, {"strcspn", "i"},
    {"memcmp", "i"}, {"toupper", "i"}, {"tolower", "i"}, {"isalpha", "i"},
    {"isdigit", "i"}, {"isspace", "i"}, {"fclose", "i"}, {"fread", "i"},
    {"fwrite", "i"}, {"fseek", "i"}, {"ftell", "i"}, {"feof", "i"}, {"ferror", "i"},
    {"fflush", "i"}, {"fgetc", "i"}, {"fputc", "i"}, {"remove", "i"}, {"rename", "i"},
    {"puts", "i"}, {"putchar", "i"}, {"fputs", "i"}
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
        return c_name(program.getMangledName(operand.op));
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
           "#include <stdlib.h>\n#include <string.h>\n#include <math.h>\n"
           "#include <ctype.h>\n#include <time.h>\n\n";
    out << "#include <stdarg.h>\n"
           "static int mxv_printf(const char *format, ...) {\n"
           "    va_list args; va_start(args, format);\n"
           "    int result = vprintf(format, args); va_end(args);\n"
           "    return result;\n"
           "}\n\n";
    out << "static char *mxvm_strncat(char *destination, const char *source, size_t limit) {\n"
           "    size_t destination_length = strlen(destination);\n"
           "    size_t source_length = strlen(source);\n"
           "    if (source_length > limit) source_length = limit;\n"
           "    memcpy(destination + destination_length, source, source_length);\n"
           "    destination[destination_length + source_length] = '\\0';\n"
           "    return destination;\n"
           "}\n\n";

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

    std::unordered_set<std::string> declared_functions;

    const auto declare_native = [&](const std::string &function,
                                    const NativeSignature &signature) {
        const auto symbol = signature.link_name ? signature.link_name : function;
        if (!declared_functions.insert(symbol).second)
            return;
        const std::string_view parameters = signature.parameters;
        out << "extern " << signature.result << " " << symbol;
        if (parameters.starts_with('('))
            out << parameters;
        else
            out << "(" << parameters << ")";
        out << ";\n";
    };

    for (const auto &external_function : external) {
        const auto signature = native_signatures.find(external_function.name);
        if (external_function.module && signature != native_signatures.end() &&
            external_function.mod == signature->second.module)
            declare_native(signature->first, signature->second);
    }

    // An object can call a module function imported by its root program.
    for (const auto &instruction : inc) {
        if (instruction.instruction != INVOKE)
            continue;
        const auto &name = instruction.op1.op;
        const auto signature = native_signatures.find(name);
        if (signature != native_signatures.end())
            declare_native(name, signature->second);
        else if (!c_library_results.contains(name) && !c_math_functions.contains(name))
            throw mx::Exception("C backend: no native C signature for " + name);
    }
    if (uses_std_module) {
        declare_native("set_program_args", native_signatures.at("set_program_args"));
        declare_native("free_program_args", native_signatures.at("free_program_args"));
    }

    // Object data is referenced directly by qualified operands. The external
    // function list does not track these references.
    std::unordered_set<std::string> declared_variables;
    const auto declare_variable = [&](const Operand &operand) {
        const auto &qualified = operand.op;
        const auto dot = qualified.find('.');
        if (dot == std::string::npos || vars.contains(qualified))
            return;
        const auto object = object_map.find(qualified.substr(0, dot));
        if (object == object_map.end() || object->second == nullptr)
            return;
        const auto variable = object->second->vars.find(qualified);
        if (variable == object->second->vars.end() || !declared_variables.insert(qualified).second)
            return;
        const auto &data = variable->second;
        const auto symbol = c_name(getMangledName(qualified));
        if (data.type == VarType::VAR_STRING && data.var_value.buffer_size > 0)
            out << "extern char " << symbol << "[" << data.var_value.buffer_size << "];\n";
        else
            out << "extern " << c_type(data.type) << " " << symbol << ";\n";
    };
    for (const auto &instruction : inc) {
        if (instruction.instruction == CALL && instruction.op1.op.find('.') != std::string::npos &&
            !labels.contains(instruction.op1.op)) {
            const auto symbol = c_name(instruction.op1.op);
            if (declared_functions.insert(symbol).second)
                out << "extern void " << symbol << "(void);\n";
        }
        declare_variable(instruction.op1);
        declare_variable(instruction.op2);
        declare_variable(instruction.op3);
        for (const auto &operand : instruction.vop)
            declare_variable(operand);
    }

    out << "\nstatic int64_t mxv_rax_i; static double mxv_rax_f;\n"
           "typedef union { int64_t i; double f; void *p; } mxv_stack_value;\n"
           "static mxv_stack_value mxv_stack[4096]; static size_t mxv_sp;\n"
           "typedef struct { int zero, less, greater, status; } mxv_flags;\n\n";

    // Split only at entries with no fallthrough and no branch crossing the
    // boundary. Multiple entries into one region share a small entry switch.
    std::unordered_map<std::string, size_t> label_targets;
    std::set<size_t> entries{0};
    std::unordered_set<size_t> targets;
    for (const auto &[label, location] : labels) {
        label_targets[label] = location.first;
        if (obj && location.second)
            entries.insert(location.first);
    }
    std::vector<size_t> spans(inc.size() + 1);
    for (size_t index = 0; index < inc.size(); ++index) {
        const auto &instruction = inc[index];
        const auto op = instruction.instruction;
        const auto label = label_targets.find(instruction.op1.op);
        if (label == label_targets.end())
            continue;
        const auto dest = label->second;
        if (op == CALL) {
            entries.insert(dest);
        } else if ((op >= JMP && op <= JB) || (op >= JAE && op <= JNS)) {
            targets.insert(dest);
            const auto first = std::min(index, dest);
            spans[first] = std::max(spans[first], std::max(index, dest));
        }
    }

    // A comparison can feed a C branch directly if every flag consumer
    // has its own comparison and cannot be entered from another path.
    const auto comparison = [](Inc op) -> const char * {
        switch (op) {
        case JE: case JZ: return "==";
        case JNE: case JNZ: return "!=";
        case JL: case JB: return "<";
        case JLE: case JBE: return "<=";
        case JG: case JA: return ">";
        case JGE: case JAE: return ">=";
        default: return nullptr;
        }
    };
    bool direct_comparisons = true;
    for (size_t i = 0; i < inc.size(); ++i) {
        if (comparison(inc[i].instruction) &&
            (entries.contains(i) || targets.contains(i) ||
             (inc[i - 1].instruction != CMP && inc[i - 1].instruction != FCMP))) {
            direct_comparisons = false;
            break;
        }
    }

    std::vector<std::vector<size_t>> regions{{0}};
    size_t last_crossing = 0;
    for (size_t i = 1; i < inc.size(); ++i) {
        last_crossing = std::max(last_crossing, spans[i - 1]);
        if (!entries.contains(i))
            continue;
        const auto previous = inc[i - 1].instruction;
        if (i > last_crossing && (previous == RET || previous == DONE || previous == EXIT || previous == JMP))
            regions.emplace_back();
        regions.back().push_back(i);
    }
    std::unordered_map<size_t, std::string> calls;
    for (const auto &region : regions) {
        if (inc.empty())
            break;
        const auto function = "mxv_run_" + std::to_string(region.front());
        out << "static int " << function << "(mxv_flags *flags";
        if (region.size() > 1)
            out << ", size_t entry";
        out << ");\n";
        for (const auto entry : region) {
            calls[entry] = function + "(flags" + (region.size() > 1 ? ", " + std::to_string(entry) : "") + ")";
            if (entry != region.front())
                targets.insert(entry);
        }
    }
    // Falling off the instruction stream terminates the current program.
    calls[inc.size()] = "1";

    const auto target = [&](size_t index) {
        return "mxv_label_" + std::to_string(index);
    };

    auto jump = [&](const Instruction &instruction, const std::string &condition) {
        const auto it = label_targets.find(instruction.op1.op);
        if (it == label_targets.end())
            throw mx::Exception("C backend: unknown jump label: " + instruction.op1.op);
        if (instruction.instruction != JMP)
            out << "if (" << condition << ") ";
        if (it->second >= inc.size())
            out << "return 1;\n";
        else
            out << "goto " << target(it->second) << ";\n";
    };

    size_t next_region = 0;
    for (size_t index = 0; index < inc.size(); ++index) {
        const auto &instruction = inc[index];
        if (next_region < regions.size() && regions[next_region].front() == index) {
            if (next_region != 0)
                out << "}\n";
            const auto &region = regions[next_region++];
            out << "\nstatic int mxv_run_" << index << "(mxv_flags *flags";
            if (region.size() > 1) {
                out << ", size_t entry) {\nswitch (entry) {\n";
                for (const auto entry : region)
                    if (entry != index)
                        out << "case " << entry << ": goto " << target(entry) << ";\n";
                out << "}\n";
            } else {
                out << ") {\n";
            }
            out << "(void)flags;\n";
        }
        if (targets.contains(index))
            out << target(index) << ":\n";
        const auto dst = [&] { return c_name(getMangledName(instruction.op1.op)); };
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
            if (direct_comparisons) {
                if (index + 1 < inc.size()) {
                    const auto &branch = inc[index + 1];
                    if (const auto op = comparison(branch.instruction)) {
                        jump(branch, value(instruction.op1, type) + " " + op + " " + value(instruction.op2, type));
                        ++index;
                    }
                }
                break;
            }
            out << "flags->zero = (" << value(instruction.op1, type) << " == " << value(instruction.op2, type) << ");\n"
                << "flags->less = (" << value(instruction.op1, type) << " < " << value(instruction.op2, type) << ");\n"
                << "flags->greater = (" << value(instruction.op1, type) << " > " << value(instruction.op2, type) << ");\n";
            break;
        }
        case JMP: jump(instruction, "1"); break;
        case JE: case JZ: jump(instruction, "flags->zero"); break;
        case JNE: case JNZ: jump(instruction, "!flags->zero"); break;
        case JL: case JB: jump(instruction, "flags->less"); break;
        case JLE: case JBE: jump(instruction, "flags->less || flags->zero"); break;
        case JG: case JA: jump(instruction, "flags->greater"); break;
        case JGE: case JAE: jump(instruction, "flags->greater || flags->zero"); break;
        case JC: jump(instruction, "0"); break;
        case JNC: jump(instruction, "1"); break;
        case JP: jump(instruction, "0"); break;
        case JNP: jump(instruction, "1"); break;
        case JO: jump(instruction, "0"); break;
        case JNO: jump(instruction, "1"); break;
        case JS: jump(instruction, "0"); break;
        case JNS: jump(instruction, "1"); break;
        case EXIT:
            out << "flags->status = (int)" << value(instruction.op1) << ";\n";
            out << "return 1;\n";
            break;
        case DONE: out << "return 1;\n"; break;
        case RET: out << "return 0;\n"; break;
        case CALL: {
            const auto it = label_targets.find(instruction.op1.op);
            if (it == label_targets.end()) {
                if (instruction.op1.op.find('.') == std::string::npos)
                    throw mx::Exception("C backend: unknown call label: " + instruction.op1.op);
                out << c_name(instruction.op1.op) << "();\n";
            } else {
                out << "if (" << calls.at(it->second) << ") return 1;\n";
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
            const auto args = instruction_args(instruction);
            const auto format = value(instruction.op1, VarType::VAR_STRING);
            if (args.empty() && isVariable(instruction.op1.op)) {
                out << "printf(\"%s\", " << format << ");\n";
            } else {
                // A runtime format with arguments retains printf semantics.
                out << (isVariable(instruction.op1.op) ? "mxv_printf(" : "printf(") << format;
                for (const auto &arg : args)
                    out << ", " << value(arg, operand_type(*this, arg));
                out << ");\n";
            }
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
            const auto native = native_signatures.find(function);
            const auto symbol = native != native_signatures.end() && native->second.link_name
                ? native->second.link_name : function == "abs" ? "llabs"
                : function == "strncat" ? "mxvm_strncat" : function;
            const auto return_slot = native != native_signatures.end() ? native->second.return_slot
                : c_math_functions.contains(function) ? "f" : c_library_results.at(function);
            // MXVM can save a C pointer result in an integer temporary before
            // moving the same bits into a pointer variable.
            if (return_slot && *return_slot == 'p')
                out << "mxv_rax_i = (int64_t)(intptr_t)";
            else if (return_slot)
                out << "mxv_rax_" << return_slot << " = ";
            out << symbol << "(";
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
        case RETURN: {
            const auto type = getVariable(instruction.op1.op).type;
            out << dst() << " = ";
            if (type == VarType::VAR_POINTER || type == VarType::VAR_STRING || type == VarType::VAR_EXTERN)
                out << "(" << c_type(type) << ")(uintptr_t)mxv_rax_i;\n";
            else
                out << "mxv_rax_" << (type == VarType::VAR_FLOAT ? "f" : "i") << ";\n";
            break;
        }
        default:
            throw mx::Exception("C backend: unsupported instruction " + std::to_string(static_cast<unsigned>(instruction.instruction)));
        }
    }
    if (!inc.empty()) {
        const auto last = inc.back().instruction;
        if (last != RET && last != DONE && last != EXIT && last != JMP)
            out << "return 1;\n";
        out << "}\n";
    }

    const auto emit_entry = [&](size_t entry) {
        out << "mxv_flags state = {0};\nmxv_flags *flags = &state;\n";
        if (obj)
            out << "mxv_sp = 0;\n";
        if (entry < inc.size())
            out << "(void)" << calls.at(entry) << ";\n";
    };
    if (!obj) {
        if (uses_std_module) {
            out << "\nint main(int mxv_argc, char **mxv_argv) {\n";
            out << "set_program_args(mxv_argc, (const char **)mxv_argv);\n";
        } else {
            out << "\nint main(void) {\n";
        }
        emit_entry(0);
        if (uses_std_module)
            out << "free_program_args();\n";
        out << "return state.status;\n}\n";
    } else {
        out << "\nvoid " << c_name(name) << "_entry(void) {\n";
        emit_entry(0);
        out << "}\n";
        for (const auto &[label, location] : labels) {
            if (location.second) {
                out << "void " << c_name(name + "." + label) << "(void) {\n";
                emit_entry(location.first);
                out << "}\n";
            }
        }
    }
}

} // namespace mxvm
