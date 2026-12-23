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
#include <charconv>
#include <limits>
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
        case '\0': out << "\\000"; break;
        default:
            if (c < 32 || c > 126)
                out << "\\" << std::oct << std::setw(3) << std::setfill('0') << static_cast<int>(c) << std::dec;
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

void Program::generic_generateCode(bool obj, std::ostream &output) {
    std::ostringstream out;
    out << std::showpoint << std::setprecision(std::numeric_limits<double>::max_digits10);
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
    const size_t n = inc.size();
    const auto branch = [](Inc op) { return (op >= JMP && op <= JB) || (op >= JAE && op <= JNS); };
    const auto boundary = [&](size_t i) { return entries.contains(i) || targets.contains(i); };
    const auto destination = [&](size_t i) {
        const auto it = label_targets.find(inc[i].op1.op);
        return it == label_targets.end() ? n : it->second;
    };
    const auto integer = [](const std::string &s, int64_t &v) {
        if (s.empty() || (s.size() > 1 && s.front() == '0')) return false;
        const auto end = s.data() + s.size();
        const auto result = std::from_chars(s.data(), end, v);
        return result.ec == std::errc{} && result.ptr == end;
    };
    const auto slot = [&](const std::string &s) {
        if (s.empty()) return std::string{};
        return s.find('.') == std::string::npos ? name + "." + s : s;
    };
    const auto defines = [](Inc op) {
        return op == MOV || op == LOAD || (op >= ADD && op <= MOD) || op == NEG ||
               op == RETURN || op == TO_INT || op == TO_FLOAT || op == ALLOC ||
               op == REALLOC || op == GETLINE || op == LEA || op == POP || op == STACK_LOAD;
    };
    const auto reads_first = [&](const Instruction &ins) {
        const auto op = ins.instruction;
        return (!defines(op) && !branch(op) && op != CALL && op != INVOKE) ||
               ((op >= ADD && op <= MOD) && ins.op3.op.empty()) || op == NEG || op == REALLOC;
    };
    struct RegionInfo {
        bool leaf = true, exits = false;
        std::set<std::string> locals, parameters, outputs;
        std::string result, signature;
        std::vector<size_t> callees;
    };
    std::vector<RegionInfo> info(regions.size());
    std::vector<size_t> owner(n + 1), refs(n + 1), pair(n, n), pending;
    std::vector<bool> omit(n), needed(n, true), copy_private(n), byte_private(n), propagate(n);
    std::unordered_set<std::string> escaped, written;
    std::unordered_map<std::string, size_t> arrays;
    std::unordered_map<std::string, std::vector<size_t>> uses;
    bool has_result = false, native_stack = true, prefix = !obj && !targets.contains(0), direct_results = true;
    for (size_t i = 0, r = 0; i < n; ++i) {
        if (r + 1 < regions.size() && regions[r + 1].front() == i) ++r;
        owner[i] = r;
        const auto &ins = inc[i];
        const auto op = ins.instruction;
        const auto &a = ins.op1.op;
        if (branch(op)) ++refs[destination(i)];
        if (op == CALL) {
            info[r].leaf = false;
            if (destination(i) < n) info[r].callees.push_back(destination(i));
        }
        if (op == EXIT || op == DONE || ((branch(op) || (op == CALL && labels.contains(a))) && destination(i) == n)
            || (i + 1 == n && op != RET && op != JMP))
            info[r].exits = true;
        if (op == LEA) escaped.insert(slot(ins.op2.op));
        if (defines(op) || op == STRING_PRINT) written.insert(slot(a));
        if (op == RETURN && i && inc[i - 1].instruction == INVOKE) {
            has_result = true;
            const auto &sym = inc[i - 1].op1.op;
            const auto kind = native_signatures.contains(sym) ? native_signatures.at(sym).return_slot :
                c_math_functions.contains(sym) ? "f" : c_library_results.at(sym);
            if (!kind || (*kind == 'f') != (getVariable(a).type == VarType::VAR_FLOAT)) direct_results = false;
        }
        if (op == RETURN && (i == 0 || boundary(i) || inc[i - 1].instruction != INVOKE))
            direct_results = false;
        if (op == STACK_SUB || op == STACK_LOAD || op == STACK_STORE ||
            (!pending.empty() && (boundary(i) || branch(op) || op == RET || op == EXIT || op == DONE)))
            native_stack = false;
        if (op == PUSH) pending.push_back(i);
        if (op == POP) {
            if (pending.empty() || inc[pending.back()].op1.op != a || !vars.contains(slot(a)) ||
                getVariable(a).type == VarType::VAR_STRING) {
                native_stack = false;
            } else {
                pair[i] = pending.back();
                pair[pending.back()] = i;
                pending.pop_back();
            }
        }
        if ((i && boundary(i)) || branch(op) || op == RET || op == DONE || op == EXIT ||
            (op == CALL && labels.contains(a))) prefix = false;
        int64_t count;
        if (prefix && op == ALLOC && ins.op2.op == "8" && integer(ins.op3.op, count) &&
            count > 0 && count <= 1048576 && vars.contains(slot(a)) &&
            getVariable(a).type == VarType::VAR_POINTER && !uses.contains(slot(a)))
            arrays[slot(a)] = count;
        const auto record = [&](const Operand &arg, bool valid_array) {
            if (arg.op.empty()) return;
            auto key = slot(arg.op);
            if (!vars.contains(key)) return;
            uses[key].push_back(i);
            if (!valid_array) arrays.erase(key);
        };
        record(ins.op1, op == FREE || (op == ALLOC && !uses.contains(slot(a))));
        record(ins.op2, (op == LOAD || op == STORE) &&
               (ins.vop.empty() || ins.vop.front().op == "8") &&
               operand_type(*this, ins.op1) == VarType::VAR_INTEGER);
        record(ins.op3, false);
        for (const auto &arg : ins.vop) record(arg, false);
    }
    native_stack &= pending.empty();
    direct_results &= has_result || !obj;
    for (bool changed = true; changed;) {
        changed = false;
        for (auto &region : info)
            for (auto dest : region.callees)
                if (!region.exits && info[owner[dest]].exits)
                    changed = region.exits = true;
    }
    const bool recursive_start = std::any_of(info.begin(), info.end(), [](const auto &fn) {
        return std::find(fn.callees.begin(), fn.callees.end(), 0) != fn.callees.end();
    });
    if (recursive_start) arrays.clear();
    for (const auto &key : escaped) arrays.erase(key);
    const bool simple = !obj && !recursive_start && native_stack && direct_comparisons && entries.size() == regions.size();
    std::vector<std::string> scalars;
    std::unordered_set<std::string> globals;
    for (const auto &[key, var] : vars) {
        if (simple && key.starts_with(name + ".") && uses.contains(key) && written.contains(key) && !escaped.contains(key) &&
            !arrays.contains(key) && var.type != VarType::VAR_STRING && var.type != VarType::VAR_EXTERN)
            scalars.push_back(key);
        else if (obj || uses.contains(key)) globals.insert(key);
    }

    /** Solve liveness in batches. Calls read their callee's inputs and returns
     * feed all continuations. A balanced save carries a value directly to its pop. */
    using Mask = uint64_t;
    for (size_t base = 0; base < scalars.size(); base += 64) {
        const auto end = std::min(base + 64, scalars.size());
        std::unordered_map<std::string, Mask> bits;
        for (size_t k = base; k < end; ++k) bits[scalars[k]] = Mask{1} << (k - base);
        const auto bit = [&](const Operand &arg) {
            const auto it = bits.find(slot(arg.op));
            return it == bits.end() ? Mask{0} : it->second;
        };
        std::vector<Mask> read(n), def(n), in(n + 1), after(n), writes(info.size()), live_out(info.size()), shared(info.size());
        for (size_t i = 0; i < n; ++i) {
            const auto &ins = inc[i];
            if (defines(ins.instruction)) def[i] = bit(ins.op1);
            if (reads_first(ins)) read[i] = bit(ins.op1);
            read[i] |= bit(ins.op2) | bit(ins.op3);
            for (const auto &arg : ins.vop) read[i] |= bit(arg);
            writes[owner[i]] |= def[i];
        }
        for (bool changed = true; changed;) {
            changed = false;
            for (size_t r = 0; r < info.size(); ++r) {
                const auto old = writes[r];
                for (auto dest : info[r].callees) writes[r] |= writes[owner[dest]];
                changed |= writes[r] != old;
            }
        }
        for (bool changed = true; changed;) {
            changed = false;
            for (size_t i = n; i-- > 0;) {
                const auto op = inc[i].instruction;
                Mask live = in[i + 1];
                if (op == RET) live = live_out[owner[i]];
                else if (op == EXIT || op == DONE) live = 0;
                else if (branch(op)) live = in[destination(i)] | (op == JMP ? 0 : live);
                else if (op == CALL && destination(i) < n) {
                    const auto dest = destination(i), callee = owner[dest];
                    const auto old = live_out[callee];
                    live_out[callee] |= live & writes[callee];
                    changed |= old != live_out[callee];
                    live = in[dest] | (live & ~writes[callee]);
                }
                after[i] = live;
                const auto inputs = op == PUSH ? read[i] & after[pair[i]] : read[i];
                const auto before = inputs | (live & ~def[i]);
                changed |= before != in[i];
                in[i] = before;
            }
        }
        for (size_t i = 0; i < n; ++i) {
            if (i + 2 < n && inc[i].instruction == INVOKE && inc[i].op1.op == "copy") {
                if (def[i + 1]) copy_private[i] = !(after[i + 2] & def[i + 1]);
                if (i + 4 < n && def[i + 2]) byte_private[i] = !(after[i + 4] & def[i + 2]);
            }
            if (i + 1 < n && def[i] && inc[i].instruction == MOV && inc[i + 1].instruction == MOV &&
                !boundary(i + 1) && inc[i].op1.op == inc[i + 1].op2.op && !(after[i + 1] & def[i]) &&
                inc[i].op1.op != inc[i + 1].op1.op && getVariable(inc[i].op1.op).type == VarType::VAR_INTEGER &&
                operand_type(*this, inc[i].op2) == VarType::VAR_INTEGER &&
                operand_type(*this, inc[i + 1].op1) == VarType::VAR_INTEGER)
                propagate[i] = true;
            if (i + 9 < n && inc[i].instruction == INVOKE && inc[i].op1.op == "strlen" &&
                inc[i + 9].op1.op == "strncat") {
                for (size_t j : {i + 1, i + 3, i + 4})
                    if (def[j]) needed[j] = (after[i + 9] & def[j]) != 0;
            }
            if (inc[i].instruction == POP && def[i]) {
                Mask modified = 0;
                for (size_t j = pair[i] + 1; j < i; ++j) {
                    modified |= def[j];
                    if (inc[j].instruction == CALL && destination(j) < n)
                        modified |= writes[owner[destination(j)]];
                }
                if (!(def[i] & after[i] & modified)) omit[i] = omit[pair[i]] = true;
            }
            if (inc[i].instruction == MOV && def[i] && !(after[i] & def[i]) &&
                inc[i].op2.op.find('.') == std::string::npos &&
                operand_type(*this, inc[i].op2) == getVariable(inc[i].op1.op).type)
                omit[i] = true;
        }
        for (size_t r = 0; r < info.size(); ++r) {
            auto &fn = info[r];
            const auto first = regions[r].front();
            shared[r] = live_out[r] | in[first];
            for (auto dest : fn.callees) shared[r] |= in[dest] | live_out[owner[dest]];
            for (size_t k = base; k < end; ++k) {
                const auto &key = scalars[k];
                const auto raw = key.substr(name.size() + 1);
                const auto mask = bits[key];
                const auto numbered = [&](std::string_view prefix) {
                    return raw.starts_with(prefix) && raw.size() > prefix.size() &&
                        raw.find_first_not_of("0123456789", prefix.size()) == std::string::npos;
                };
                if (raw != "rax" && raw != "rbx" && raw != "rcx" && raw != "rdx" && raw != "rdi" &&
                    raw != "rsi" && !numbered("r") && !numbered("xmm") && !numbered("arg")) continue;
                shared[r] &= ~mask;
                if (first && (in[first] & mask)) fn.parameters.insert(key);
                if (live_out[r] & mask) {
                    if (!fn.exits && raw == "rax" && vars.at(key).type == VarType::VAR_INTEGER)
                        fn.result = key;
                    else fn.outputs.insert(key);
                }
                bool required = (live_out[r] & mask) != 0;
                for (auto dest : fn.callees)
                    required |= ((in[dest] | live_out[owner[dest]]) & mask) != 0;
                if (required && !fn.parameters.contains(key)) fn.locals.insert(key);
            }
        }
        for (size_t k = base; k < end; ++k) {
            const auto &key = scalars[k];
            for (auto i : uses.at(key)) {
                if (omit[i]) continue;
                auto &fn = info[owner[i]];
                if (shared[owner[i]] & bits[key]) globals.insert(key);
                else if (!fn.parameters.contains(key)) fn.locals.insert(key);
            }
        }
    }
    for (const auto &[name, variable] : vars) {
        const auto symbol = c_name(getMangledName(name));
        if (!globals.contains(name)) continue;
        if (arrays.contains(name)) {
            out << "static int64_t " << symbol << "[" << arrays.at(name) << "];\n";
            continue;
        }
        const auto storage = obj ? "" : "static ";
        const auto readonly = !obj && !written.contains(name) && !escaped.contains(name);
        if (variable.type == VarType::VAR_STRING && variable.var_value.buffer_size > 0)
            out << storage << "char " << symbol << "[" << variable.var_value.buffer_size << "] = "
                << c_string(variable.var_value.str_value) << ";\n";
        else if (variable.type == VarType::VAR_STRING)
            out << storage << (readonly ? "const char *const " : "char *") << symbol << " = " << c_string(variable.var_value.str_value) << ";\n";
        else if (variable.type == VarType::VAR_FLOAT)
            out << storage << (readonly ? "const double " : "double ") << symbol << " = " << variable.var_value.float_value << ";\n";
        else if (variable.type == VarType::VAR_POINTER || variable.type == VarType::VAR_EXTERN)
            out << storage << "void *" << symbol << " = NULL;\n";
        else if (variable.type == VarType::VAR_BYTE)
            out << storage << "uint8_t " << symbol << " = " << variable.var_value.int_value << ";\n";
        else
            out << storage << (readonly ? "const int64_t " : "int64_t ") << symbol << " = " << variable.var_value.int_value << ";\n";
    }

    /** Match the Pascal string lowering as a complete sequence. Only private
     * compiler temporaries participate. Keep borrowed operands out of free(). */
    struct Join {
        size_t end = 0;
        std::vector<std::string> parts, conversions;
        std::set<std::string> temps;
        std::string result;
    };
    std::unordered_map<size_t, Join> joins;
    std::vector<std::set<std::string>> managed(info.size()), cleanup(info.size());
    const auto temporary = [&](const std::string &s) {
        return s.starts_with("_tmpptr") && vars.contains(slot(s)) &&
            !escaped.contains(slot(s)) && getVariable(s).type == VarType::VAR_POINTER;
    };
    const auto invoke = [&](size_t i, std::string_view symbol) {
        return i < n && inc[i].instruction == INVOKE && inc[i].op1.op == symbol;
    };
    const auto straight = [&](size_t begin, size_t end) {
        if (end > n) return false;
        for (size_t j = begin + 1; j < end; ++j)
            if (boundary(j)) return false;
        return true;
    };
    const auto join_step = [&](size_t i) {
        if (!invoke(i, "strlen") || !straight(i, i + 10) || !invoke(i + 2, "strlen") ||
            inc[i + 1].instruction != RETURN || inc[i + 3].instruction != RETURN ||
            inc[i + 4].instruction != MOV || inc[i + 5].instruction != ADD ||
            inc[i + 6].instruction != ADD || inc[i + 7].instruction != ALLOC ||
            !invoke(i + 8, "strncpy") || !invoke(i + 9, "strncat")) return false;
        const auto &a = inc[i + 1].op1.op, &b = inc[i + 3].op1.op, &c = inc[i + 4].op1.op;
        const auto &dest = inc[i + 7].op1.op;
        const auto matches = [&](size_t j, const std::string &s, const std::string &length) {
            const auto args = instruction_args(inc[j]);
            return args.size() == 3 && args[0].op == dest && args[1].op == s && args[2].op == length;
        };
        return temporary(dest) && dest != inc[i].op2.op && dest != inc[i + 2].op2.op &&
            a != b && a != c && b != c && inc[i + 4].op2.op == a &&
            inc[i + 5].op1.op == c && inc[i + 5].op2.op == b && inc[i + 5].op3.op.empty() &&
            inc[i + 6].op1.op == c && inc[i + 6].op2.op == "1" && inc[i + 6].op3.op.empty() &&
            inc[i + 7].op2.op == "1" && inc[i + 7].op3.op == c &&
            matches(i + 8, inc[i].op2.op, a) && matches(i + 9, inc[i + 2].op2.op, b) &&
            !needed[i + 1] && !needed[i + 3] && !needed[i + 4];
    };
    const auto conversion = [&](size_t i) {
        return invoke(i, "inttostr") && straight(i, i + 3) && inc[i + 1].instruction == RETURN &&
            temporary(inc[i + 1].op1.op) && join_step(i + 2) && inc[i + 1].op1.op == inc[i + 4].op2.op;
    };
    if (simple && direct_results) {
        for (size_t i = 0; i < n; ++i) {
            if (!invoke(i, "strlen") && !invoke(i, "inttostr")) continue;
            Join join;
            size_t j = i;
            while (j < n && (j == i || !boundary(j))) {
                const bool convert = conversion(j);
                const auto k = j + (convert ? 2 : 0);
                if (!join_step(k) || (j != i && inc[k].op2.op != join.result)) break;
                const auto &right = inc[k + 2].op2.op;
                if (temporary(right) && !convert) break;
                if (j == i) join.parts.push_back(c_operand(*this, inc[k].op2));
                if (convert) {
                    if (inc[k].op2.op == right || join.temps.contains(inc[j].op2.op)) break;
                    join.temps.insert(right);
                    join.parts.push_back("mxv_part_" + std::to_string(join.conversions.size()));
                    join.conversions.push_back(c_operand(*this, inc[j].op2));
                } else join.parts.push_back(c_operand(*this, inc[k + 2].op2));
                join.result = inc[k + 7].op1.op;
                join.temps.insert(join.result);
                j = k + 10;
            }
            if (join.result.empty()) continue;
            const auto r = owner[i];
            bool safe = true;
            for (const auto &temp : join.temps) {
                for (auto use : uses.at(slot(temp))) {
                    if (use < j || owner[use] != r) continue;
                    const auto &next = inc[use];
                    if (next.instruction == FREE || (defines(next.instruction) && next.op1.op == temp)) break;
                    if (temp != join.result) safe = false;
                }
            }
            bool released = false;
            for (auto use : uses.at(slot(join.result)))
                if (use >= j && owner[use] == r && inc[use].instruction == FREE) released = true;
            if (!released) {
                for (auto use : uses.at(slot(join.result))) {
                    if (use < j || owner[use] != r) continue;
                    const auto &ins = inc[use];
                    if (invoke(use, "mxvk_console_print")) continue;
                    if (ins.instruction != MOV || !info[r].locals.contains(slot(ins.op1.op))) {
                        safe = false;
                        break;
                    }
                    for (auto other : uses.at(slot(ins.op1.op)))
                        if (owner[other] == r && !invoke(other, "mxvk_sprite_load") &&
                            !(inc[other].instruction == MOV && inc[other].op1.op == ins.op1.op) && !omit[other])
                            safe = false;
                }
            }
            if (!safe) continue;
            join.end = j;
            managed[r].insert(join.temps.begin(), join.temps.end());
            cleanup[r].insert(join.result);
            joins.emplace(i, std::move(join));
            i = j - 1;
        }
    }
    std::unordered_set<size_t> byte_tests, owned_copies;
    if (simple && direct_results) {
        for (size_t i = 1; i + 2 < n; ++i) {
            if (!invoke(i, "copy") || !straight(i, i + 3) || inc[i + 1].instruction != RETURN ||
                !temporary(inc[i + 1].op1.op) || inc[i + 2].instruction != MOV ||
                inc[i + 2].op2.op != inc[i + 1].op1.op || !copy_private[i]) continue;
            const auto r = owner[i];
            const auto &alias = inc[i + 2].op1.op;
            if (!info[r].locals.contains(slot(alias)) || getVariable(alias).type != VarType::VAR_POINTER) continue;
            if (straight(i - 1, i + 5) && inc[i - 1].instruction == MOV && inc[i - 1].op2.op == "1" &&
                inc[i].vop.size() == 1 && inc[i].vop.front().op == inc[i - 1].op1.op &&
                invoke(i + 3, "mxvk_console_text_equal") && inc[i + 3].op2.op == alias &&
                inc[i + 4].instruction == RETURN && byte_private[i]) {
                const auto &text = inc[i + 3].op3.op;
                if (vars.contains(slot(text)) && !written.contains(slot(text)) && !escaped.contains(slot(text)) &&
                    getVariable(text).type == VarType::VAR_STRING && !getVariable(text).var_value.buffer_size &&
                    getVariable(text).var_value.str_value.size() == 1 && getVariable(text).var_value.str_value[0]) {
                    byte_tests.insert(i);
                    continue;
                }
            }
            bool borrowed = true;
            for (auto j : uses.at(slot(alias))) {
                if (owner[j] != r || j == i + 2) continue;
                if ((inc[j].instruction == MOV && inc[j].op1.op == alias) || invoke(j, "strlen") ||
                    invoke(j, "mxvk_console_text_equal") || invoke(j, "mxvk_console_print") ||
                    (invoke(j, "strncat") && inc[j].op3.op == alias && inc[j].op2.op != alias)) continue;
                borrowed = false;
            }
            if (borrowed && !info[r].exits) {
                owned_copies.insert(i);
                cleanup[r].insert("_copy_" + std::to_string(i));
            }
        }
    }
    if (!joins.empty())
        out << R"(
static char *mxv_join(const char *const *parts, size_t *lengths, size_t count) {
    size_t total = 0;
    for (size_t i = 0; i < count; ++i) {
        if (!parts[i]) abort();
        lengths[i] = strlen(parts[i]);
        if (lengths[i] >= SIZE_MAX - total) abort();
        total += lengths[i];
    }
    char *result = malloc(total + 1);
    if (!result) abort();
    size_t offset = 0;
    for (size_t i = 0; i < count; ++i) {
        memcpy(result + offset, parts[i], lengths[i]);
        offset += lengths[i];
    }
    result[offset] = 0;
    return result;
}
)";
    if (!native_stack)
        out << "typedef union { int64_t i; double f; void *p; } mxv_stack_value;\n"
               "static mxv_stack_value mxv_stack[4096]; static size_t mxv_sp;\n";
    if (!direct_comparisons)
        out << "typedef struct { int zero, less, greater, status; } mxv_flags;\n";
    if (!direct_results)
        out << "static int64_t mxv_rax_i;\nstatic double mxv_rax_f;\n";
    out << "#ifndef MXV_BOUNDS_CHECK\n#define MXV_BOUNDS_CHECK 1\n#endif\n";
    std::unordered_map<size_t, std::string> calls;
    for (size_t r = 0; r < regions.size() && n; ++r) {
        const auto &region = regions[r];
        auto &fn = info[r];
        const auto first = region.front();
        const auto limit = r + 1 == regions.size() ? n : regions[r + 1].front();
        auto function = "mxv_run_" + std::to_string(first);
        for (const auto &[label, location] : labels)
            if (location.first == first && (label.starts_with("FUNC_") || label.starts_with("PROC_"))) {
                function += "_" + c_name(label);
                break;
            }
        const bool status = !simple || fn.exits;
        std::string params, args;
        if (status) {
            params = direct_comparisons ? "int *flags" : "mxv_flags *flags";
            args = "flags";
        }
        for (const auto &key : fn.parameters) {
            if (!params.empty()) {
                params += ", ";
                args += ", ";
            }
            const auto symbol = c_name(getMangledName(key));
            params += std::string(c_type(vars.at(key).type)) + " " + symbol;
            args += symbol;
        }
        for (const auto &key : fn.outputs) {
            if (!params.empty()) {
                params += ", ";
                args += ", ";
            }
            const auto symbol = c_name(getMangledName(key));
            params += std::string(c_type(vars.at(key).type)) + " *out_" + symbol;
            args += "&" + symbol;
        }
        if (region.size() > 1) params += ", size_t entry";
        fn.signature = simple && fn.leaf && limit - first <= 128 ? "static inline " : "static ";
        fn.signature += status ? "int " : fn.result.empty() ? "void " : "int64_t ";
        fn.signature += function + "(" + (params.empty() ? "void" : params) + ")";
        out << fn.signature << ";\n";
        for (const auto entry : region) {
            calls[entry] = function + "(" + args + (region.size() > 1 ? ", " + std::to_string(entry) : "") + ")";
            if (entry != first) targets.insert(entry);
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
        if (condition != "1" && instruction.instruction != JMP)
            out << "if (" << condition << ") ";
        if (it->second >= inc.size())
            out << "return 1;\n";
        else
            out << "goto " << target(it->second) << ";\n";
    };

    /** A private single-assignment index remains in range past a join if no
     * preceding branch can bypass the check and enter the remainder of the function. */
    std::vector<size_t> crossing(n);
    size_t farthest = 0;
    for (size_t i = 0; i < n; ++i) {
        crossing[i] = farthest;
        if (branch(inc[i].instruction)) farthest = std::max(farthest, destination(i));
    }
    std::unordered_map<std::string, int64_t> checked, dominating;
    struct CachedLoad { std::string array, index, result; };
    std::vector<CachedLoad> loads;
    size_t next_region = 0;
    for (size_t index = 0; index < inc.size(); ++index) {
        const auto &instruction = inc[index];
        if (next_region < regions.size() && regions[next_region].front() == index) {
            if (next_region != 0)
                out << "}\n";
            const auto &region = regions[next_region++];
            const auto &fn = info[next_region - 1];
            out << "\n" << fn.signature << " {\n";
            for (const auto &temp : cleanup[next_region - 1])
                out << "void *mxv_owned" << temp << " = NULL;\n";
            for (const auto &key : fn.locals) {
                const auto &var = vars.at(key);
                out << c_type(var.type) << " " << c_name(getMangledName(key)) << " = ";
                if (index == 0 && var.type == VarType::VAR_FLOAT) out << var.var_value.float_value;
                else if (index == 0 && (var.type == VarType::VAR_INTEGER || var.type == VarType::VAR_BYTE))
                    out << var.var_value.int_value;
                else out << "0";
                out << ";\n";
            }
            if (region.size() > 1) {
                out << "switch (entry) {\n";
                for (const auto entry : region)
                    if (entry != index)
                        out << "case " << entry << ": goto " << target(entry) << ";\n";
                out << "}\n";
            }
            if (!simple || fn.exits) out << "(void)flags;\n";
        }
        const auto &fn = info[next_region - 1];
        if (targets.contains(index)) out << target(index) << ": ;\n";
        const auto r = owner[index];
        if (boundary(index) || instruction.instruction == CALL || instruction.instruction == INVOKE ||
            instruction.instruction == STORE || propagate[index])
            loads.clear();
        else if (defines(instruction.instruction)) {
            const auto key = slot(instruction.op1.op);
            std::erase_if(loads, [&](const auto &load){ return load.index == key || load.result == key; });
        }
        if (byte_tests.contains(index)) {
            const auto line = c_operand(*this, instruction.op2);
            const auto pos = c_operand(*this, instruction.op3);
            out << c_operand(*this, inc[index + 4].op1) << " = " << line << " && " << pos << " > 0 && (uint64_t)"
                << pos << " <= strlen(" << line << ") && ((const unsigned char *)" << line << ")[" << pos
                << " - 1] == (unsigned char)" << c_operand(*this, inc[index + 3].op3) << "[0];\n";
            index += 4;
            checked.clear();
            continue;
        }
        if (owned_copies.contains(index)) {
            out << "free(mxv_owned_copy_" << index << ");\nmxv_owned_copy_" << index << " = ";
        }
        if (const auto it = joins.find(index); it != joins.end()) {
            const auto &join = it->second;
            out << "{\n";
            for (size_t k = 0; k < join.conversions.size(); ++k)
                out << "char *mxv_part_" << k << " = inttostr(" << join.conversions[k] << ");\n";
            out << "const char *mxv_parts[] = {";
            for (size_t k = 0; k < join.parts.size(); ++k)
                out << (k ? ", " : "") << join.parts[k];
            out << "};\nsize_t mxv_lengths[" << join.parts.size() << "];\n"
                << c_name(getMangledName(join.result)) << " = mxv_owned" << join.result
                << " = mxv_join(mxv_parts, mxv_lengths, " << join.parts.size() << ");\n";
            for (size_t k = 0; k < join.conversions.size(); ++k) out << "free(mxv_part_" << k << ");\n";
            out << "}\n";
            index = join.end - 1;
            checked.clear();
            continue;
        }
        if (instruction.instruction == FREE && managed[r].contains(instruction.op1.op)) {
            if (cleanup[r].contains(instruction.op1.op))
                out << "free(mxv_owned" << instruction.op1.op << "); mxv_owned" << instruction.op1.op << " = NULL;\n";
            continue;
        }
        if (entries.contains(index)) dominating.clear();
        if (boundary(index)) checked = dominating;
        if (omit[index]) continue;
        if (instruction.instruction == CALL || instruction.instruction == INVOKE || instruction.instruction == STORE) {
            if (instruction.instruction == INVOKE) checked.clear();
            std::erase_if(checked, [&](const auto &item){ return !fn.locals.contains(slot(item.first)); });
        }
        if (defines(instruction.instruction)) checked.erase(slot(instruction.op1.op));
        const auto dst = [&] { return c_name(getMangledName(instruction.op1.op)); };
        const auto value = [&](const Operand &operand, VarType type = VarType::VAR_INTEGER) {
            return c_operand(*this, operand, type);
        };
        switch (instruction.instruction) {
        case MOV: {
            if (propagate[index] && !omit[index + 1]) {
                out << value(inc[index + 1].op1) << " = " << value(instruction.op2) << ";\n";
                checked.erase(slot(inc[++index].op1.op));
                break;
            }
            const auto type = getVariable(instruction.op1.op).type;
            const auto &destination = getVariable(instruction.op1.op);
            if (type == operand_type(*this, instruction.op2) && (type == VarType::VAR_INTEGER || type == VarType::VAR_FLOAT))
                out << dst() << " = " << value(instruction.op2, type) << ";\n";
            else if (type == VarType::VAR_STRING && destination.var_value.buffer_size > 0)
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
                        const auto i = index;
                        const auto &x = instruction.op1.op;
                        const auto &y = instruction.op2.op;
                        const auto test = value(instruction.op1, type) + " " + op + " " + value(instruction.op2, type);
                        int64_t a, b;
                        if (type == VarType::VAR_INTEGER && integer(x, a) && integer(y, b)) {
                            const std::string_view relation(op);
                            const bool taken = relation == "==" ? a == b : relation == "!=" ? a != b :
                                relation == "<" ? a < b : relation == ">" ? a > b : relation == "<=" ? a <= b : a >= b;
                            ++index;
                            if (taken) {
                                const auto dest = destination(index);
                                while (index + 1 < n && !boundary(index + 1)) ++index;
                                if (dest != index + 1 || dest == n) jump(branch, "1");
                            }
                            break;
                        }
                        if (destination(i + 1) == i + 2 && i + 2 < n) {
                            ++index;
                            break;
                        }
                        if (type == VarType::VAR_INTEGER && y == "0" && i + 5 < n &&
                            branch.instruction == JL && destination(i + 1) == i + 4 &&
                            branch.op1.op.starts_with("IDX_OOB_") && inc[i + 3].op1.op.starts_with("IDX_OK_") &&
                            inc[i + 2].instruction == CMP && inc[i + 2].op1.op == x &&
                            integer(inc[i + 2].op2.op, b) && b >= 0 &&
                            inc[i + 3].instruction == JLE && destination(i + 3) == i + 5 &&
                            inc[i + 4].instruction == EXIT && inc[i + 4].op1.op == "1" &&
                            !boundary(i + 2) && !entries.contains(i + 4) && refs[i + 4] == 1 &&
                            operand_type(*this, instruction.op1) == VarType::VAR_INTEGER) {
                            if (!checked.contains(slot(x)) || checked.at(slot(x)) > b) {
                                out << "if (MXV_BOUNDS_CHECK && (uint64_t)" << value(instruction.op1)
                                    << " > UINT64_C(" << b << ")) { *flags = 1; return 1; }\n";
                                const auto key = slot(x);
                                checked[key] = b;
                                if (crossing[i] <= i && fn.locals.contains(key) &&
                                    std::none_of(uses.at(key).begin(), uses.at(key).end(), [&](size_t use) {
                                        return owner[use] == r && use >= i && !omit[use] &&
                                            defines(inc[use].instruction) && slot(inc[use].op1.op) == key;
                                    }))
                                    dominating[key] = b;
                            }
                            if (refs[i + 5] == 1 && !entries.contains(i + 5)) targets.erase(i + 5);
                            index += 4;
                            break;
                        }
                        if (type == VarType::VAR_INTEGER && branch.instruction == JE &&
                            operand_type(*this, instruction.op1) == VarType::VAR_INTEGER) {
                            size_t j = i;
                            std::set<int64_t> cases;
                            while (j + 1 < n && (i == j || !boundary(j)) && inc[j].instruction == CMP &&
                                   inc[j].op1.op == x && integer(inc[j].op2.op, b) &&
                                   inc[j + 1].instruction == JE && destination(j + 1) < n && cases.insert(b).second)
                                j += 2;
                            if (j >= i + 6) {
                                out << "switch (" << value(instruction.op1) << ") {\n";
                                for (size_t k = i; k < j; k += 2)
                                    out << "case " << inc[k].op2.op << ": goto " << target(destination(k + 1)) << ";\n";
                                out << "}\n";
                                index = j - 1;
                                break;
                            }
                        }
                        const bool two = i + 4 < n && inc[i + 2].instruction == CMP && !boundary(i + 2)
                            && comparison(inc[i + 3].instruction) && destination(i + 1) == destination(i + 3)
                            && operand_type(*this, inc[i + 2].op1) == VarType::VAR_INTEGER
                            && operand_type(*this, inc[i + 2].op2) == VarType::VAR_INTEGER;
                        const auto m = i + (two ? 4 : 2);
                        if (m + 3 < n && destination(i + 1) == m + 2 && !boundary(m) && !boundary(m + 1) &&
                            !entries.contains(m + 2) && refs[m + 2] == (two ? 2U : 1U) &&
                            inc[m].instruction == MOV && inc[m + 1].instruction == JMP && destination(m + 1) == m + 3 &&
                            inc[m + 2].instruction == MOV && inc[m].op1.op == inc[m + 2].op1.op &&
                            !omit[m] && !omit[m + 2] && operand_type(*this, inc[m].op1) == VarType::VAR_INTEGER &&
                            ((inc[m].op2.op == "0" && inc[m + 2].op2.op == "1") ||
                             (inc[m].op2.op == "1" && inc[m + 2].op2.op == "0"))) {
                            const bool invert = inc[m].op2.op == "1";
                            out << value(inc[m].op1) << " = " << (invert ? "!(" : "(") << test << ")";
                            if (two)
                                out << (invert ? " && !(" : " || (") << value(inc[i + 2].op1) << " "
                                    << comparison(inc[i + 3].instruction) << " " << value(inc[i + 2].op2) << ")";
                            out << ";\n";
                            index = m + 2;
                            break;
                        }
                        jump(branch, test);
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
        case JMP: if (destination(index) != index + 1 || index + 1 == n) jump(instruction, "1"); break;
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
            out << (direct_comparisons ? "*flags = (int)" : "flags->status = (int)") << value(instruction.op1) << ";\n";
            out << "return 1;\n";
            break;
        case DONE: out << "return 1;\n"; break;
        case RET:
            for (const auto &key : fn.outputs) {
                const auto sym = c_name(getMangledName(key));
                out << "*out_" << sym << " = " << sym << ";\n";
            }
            for (const auto &temp : cleanup[r]) out << "free(mxv_owned" << temp << ");\n";
            if (!fn.result.empty()) out << "return " << c_name(getMangledName(fn.result)) << ";\n";
            else out << (fn.exits || !simple ? "return 0;\n" : "return;\n");
            break;
        case CALL: {
            const auto it = label_targets.find(instruction.op1.op);
            if (it == label_targets.end()) {
                if (instruction.op1.op.find('.') == std::string::npos)
                    throw mx::Exception("C backend: unknown call label: " + instruction.op1.op);
                out << c_name(instruction.op1.op) << "();\n";
            } else {
                const auto dest = it->second;
                if (dest == n || !simple || info[owner[dest]].exits)
                    out << "if (" << calls.at(dest) << ") return 1;\n";
                else {
                    const auto &result = info[owner[dest]].result;
                    if (!result.empty()) out << c_name(getMangledName(result)) << " = ";
                    out << calls.at(dest) << ";\n";
                }
            }
            break;
        }
        case ALLOC: {
            if (arrays.contains(slot(instruction.op1.op))) break;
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
        case FREE: if (!arrays.contains(slot(instruction.op1.op))) out << "free(" << value(instruction.op1, VarType::VAR_POINTER) << ");\n"; break;
        case LOAD: {
            const auto index = instruction.op3.op.empty() ? "0" : value(instruction.op3);
            if (arrays.contains(slot(instruction.op2.op))) {
                const auto array = slot(instruction.op2.op), subscript = slot(instruction.op3.op);
                const auto found = std::find_if(loads.begin(), loads.end(), [&](const auto &load){
                    return load.array == array && load.index == subscript;
                });
                if (found != loads.end()) out << dst() << " = " << c_name(getMangledName(found->result)) << ";\n";
                else {
                    out << dst() << " = " << value(instruction.op2) << "[" << index << "];\n";
                    const auto result = slot(instruction.op1.op);
                    if (result != subscript && vars.contains(result) && !escaped.contains(result))
                        loads.push_back({array, subscript, result});
                }
                break;
            }
            const auto stride = instruction.vop.empty() || instruction.vop.front().op.empty() ? "8" : value(instruction.vop.front());
            out << "memcpy(&" << dst() << ", (const unsigned char *)" << value(instruction.op2, VarType::VAR_POINTER)
                << " + (size_t)(" << index << ") * (size_t)(" << stride << "), sizeof(" << dst() << "));\n";
            break;
        }
        case STORE: {
            const auto source_type = operand_type(*this, instruction.op1);
            const auto index = instruction.op3.op.empty() ? "0" : value(instruction.op3);
            if (arrays.contains(slot(instruction.op2.op))) {
                out << value(instruction.op2) << "[" << index << "] = " << value(instruction.op1) << ";\n";
                break;
            }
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
            if (native_stack) {
                out << "{ " << c_type(operand_type(*this, instruction.op1)) << " mxv_saved_" << index << " = " << dst() << ";\n";
                break;
            }
            const auto type = operand_type(*this, instruction.op1);
            if (type == VarType::VAR_FLOAT) out << "mxv_stack[mxv_sp++].f = " << value(instruction.op1, type) << ";\n";
            else if (type == VarType::VAR_POINTER || type == VarType::VAR_EXTERN || type == VarType::VAR_STRING) out << "mxv_stack[mxv_sp++].p = (void *)" << value(instruction.op1, type) << ";\n";
            else out << "mxv_stack[mxv_sp++].i = " << value(instruction.op1, type) << ";\n";
            break;
        }
        case POP: {
            if (native_stack) {
                out << dst() << " = mxv_saved_" << pair[index] << "; }\n";
                break;
            }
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
                out << dst() << " = malloc(strlen(mxv_line) + 1); if (" << dst() << ") memcpy(" << dst()
                    << ", mxv_line, strlen(mxv_line) + 1);";
            out << " } }\n";
            break;
        }
        case PRINT: {
            const auto args = instruction_args(instruction);
            const auto format = value(instruction.op1, VarType::VAR_STRING);
            const auto literal = [&](const std::string &key, const std::string &text) {
                return !obj && vars.contains(slot(key)) && !written.contains(slot(key)) && !escaped.contains(slot(key)) &&
                    getVariable(key).type == VarType::VAR_STRING && getVariable(key).var_value.buffer_size == 0 &&
                    getVariable(key).var_value.str_value == text;
            };
            if (args.size() == 1 && (operand_type(*this, args.front()) == VarType::VAR_STRING ||
                operand_type(*this, args.front()) == VarType::VAR_POINTER) && literal(instruction.op1.op, "%s") && index + 1 < n && !boundary(index + 1) &&
                inc[index + 1].instruction == PRINT && instruction_args(inc[index + 1]).empty() &&
                literal(inc[index + 1].op1.op, "\n")) {
                out << "puts(" << value(args.front(), VarType::VAR_STRING) << ");\n";
                ++index;
            } else if (args.empty() && isVariable(instruction.op1.op)) {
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
            if (direct_results) {
                if (index + 1 < n && inc[index + 1].instruction == RETURN) {
                    const auto &dest = inc[++index].op1.op;
                    const auto type = getVariable(dest).type;
                    const bool ptr = type == VarType::VAR_POINTER || type == VarType::VAR_EXTERN || type == VarType::VAR_STRING;
                    out << c_name(getMangledName(dest)) << " = (" << c_type(type) << ")";
                    if (ptr || (return_slot && *return_slot == 'p')) out << "(intptr_t)";
                } else out << "(void)";
            } else if (return_slot && *return_slot == 'p')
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
            if (!direct_results && !return_slot)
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
        if (!direct_comparisons) out << "mxv_flags state = {0}; mxv_flags *flags = &state; (void)flags;\n";
        else out << "int status = 0; int *flags = &status; (void)flags;\n";
        if (obj && !native_stack)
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
        out << (direct_comparisons ? "return status;\n}\n" : "return state.status;\n}\n");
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
    /** Lowering can remove the final use of a private declaration or label.
     * Count identifier tokens by function so shadowed locals stay independent. */
    const auto code = out.str();
    std::istringstream lines(code);
    std::vector<std::string> source;
    std::unordered_map<std::string, size_t> counts;
    std::unordered_set<std::string> referenced;
    std::vector<size_t> scope;
    size_t function = 0;
    for (std::string line; std::getline(lines, line);) {
        if (line.starts_with("static ") && line.ends_with(" {")) ++function;
        source.push_back(line);
        scope.push_back(function);
        for (size_t i = 0; i < line.size();) {
            if (line[i] == '"') {
                for (++i; i < line.size() && line[i] != '"'; ++i)
                    if (line[i] == '\\' && i + 1 < line.size()) ++i;
                ++i;
                continue;
            }
            if (!std::isalpha(static_cast<unsigned char>(line[i])) && line[i] != '_') { ++i; continue; }
            const size_t start = i++;
            while (i < line.size() && (std::isalnum(static_cast<unsigned char>(line[i])) || line[i] == '_')) ++i;
            const auto token = line.substr(start, i - start);
            if (!token.starts_with("mxv")) continue;
            ++counts[token];
            ++counts[std::to_string(function) + token];
            if (token.starts_with("mxv_label_") && start) referenced.insert(token);
        }
    }
    for (size_t i = 0; i < source.size(); ++i) {
        const auto &line = source[i];
        if ((line.starts_with("static int mxv_printf(") && counts["mxv_printf"] == 1) ||
            (line.starts_with("static char *mxvm_strncat(") && counts["mxvm_strncat"] == 1)) {
            while (i < source.size() && source[i] != "}") ++i;
            continue;
        }
        if (line.starts_with("mxv_label_") && line.ends_with(": ;") &&
            !referenced.contains(line.substr(0, line.size() - 3))) continue;
        if ((line == "static int64_t mxv_rax_i;" && counts["mxv_rax_i"] == 1) ||
            (line == "static double mxv_rax_f;" && counts["mxv_rax_f"] == 1)) continue;
        const bool local = simple && (line.starts_with("int64_t ") || line.starts_with("uint8_t ") ||
            line.starts_with("double ") || line.starts_with("void * "));
        if (local || line.starts_with("static ")) {
            const auto pos = line.find("mxv_");
            if (pos != std::string::npos && line.find(" = ") != std::string::npos && !line.ends_with("{")) {
                const auto token = line.substr(pos, line.find_first_of(" [", pos) - pos);
                if (counts[(local ? std::to_string(scope[i]) : "") + token] == 1) continue;
            }
        }
        output << line << '\n';
    }
}

} // namespace mxvm
