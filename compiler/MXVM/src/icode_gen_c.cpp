/**
 * @file icode_gen_c.cpp
 * @brief Portable C backend for the MXVM instruction stream.
 *
 * Straight-line instructions and branches use ordinary C control flow over
 * the lowered MXVM IR. Calls use the C ABI, so the existing static module
 * libraries (std, io, string, and sdl) can be linked without a second runtime.
 */
#include "native_math.hpp"
#include "native_return_moves.hpp"
#include "mxvm/icode.hpp"
#include "../modules/mxvk/mxvk_api.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <limits>
#include <map>
#include <optional>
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

std::string c_integer(int64_t value) {
    return value == std::numeric_limits<int64_t>::min() ? "INT64_MIN" : std::to_string(value);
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

using mxvm::native::c_math_functions;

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
    {"realtostr", {"string", "char *", "double", "p"}},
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
    {"bind_gamepad", {"sdl", "void", "int64_t, int64_t", nullptr}},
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
    if (operand.op == "-9223372036854775808") return "INT64_MIN";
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

// Index the narrow-string arguments in a static printf format. Width and
// precision can consume arguments of their own, including positional ones.
std::set<size_t> printf_strings(std::string_view format) {
    std::set<size_t> strings;
    size_t next = 0;
    const auto position = [&](size_t &i) -> std::optional<size_t> {
        const auto begin = i;
        while (i < format.size() && std::isdigit(static_cast<unsigned char>(format[i]))) ++i;
        if (i > begin && i < format.size() && format[i] == '$') {
            size_t index = 0;
            const auto parsed = std::from_chars(format.data() + begin, format.data() + i, index);
            ++i;
            if (parsed.ec == std::errc{} && index) return index - 1;
        } else i = begin;
        return std::nullopt;
    };
    for (size_t i = 0; i < format.size();) {
        if (format[i++] != '%') continue;
        if (i < format.size() && format[i] == '%') { ++i; continue; }
        const auto argument = position(i);
        bool wide = false;
        for (; i < format.size(); ++i) {
            const auto ch = format[i];
            if (ch == '*') {
                ++i;
                if (!position(i)) ++next;
                --i;
            } else if (std::string_view("hljztL").find(ch) != std::string_view::npos) {
                wide |= ch == 'l';
            } else if (std::string_view("diouxXfFeEgGaAcspnCS").find(ch) != std::string_view::npos) {
                const auto index = argument ? *argument : next++;
                if (ch == 's' && !wide) strings.insert(index);
                ++i;
                break;
            } else if (std::string_view("-+ #0'.123456789").find(ch) == std::string_view::npos) {
                ++i;
                break;
            }
        }
    }
    return strings;
}

} // namespace

void Program::generic_generateCode(bool obj, std::ostream &output) {
    std::ostringstream out;
    out << std::showpoint << std::setprecision(std::numeric_limits<double>::max_digits10);
    bool uses_std_module = false;
    for (const auto &external_function : external)
        if (external_function.mod == "std") { uses_std_module = true; break; }
    output << "/* Generated by MXVM --target generic. */\n";
    out << "static int mxv_printf(const char *format, ...) {\n"
           "    va_list args; va_start(args, format);\n"
           "    int result = vprintf(format, args); va_end(args);\n"
           "    return result;\n"
           "}\n\n";
    out << "static char *mxvm_strncpy(char *destination, const char *source, size_t limit) {\n"
           "    size_t source_length = strlen(source);\n"
           "    if (source_length > limit) source_length = limit;\n"
           "    memcpy(destination, source, source_length);\n"
           "    destination[source_length] = '\\0';\n"
           "    return destination;\n"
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
    if (!obj && uses_std_module) {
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
        std::set<std::string> locals, parameters, outputs, persistent;
        std::string result, signature;
        std::vector<size_t> callees;
    };
    std::vector<RegionInfo> info(regions.size());
    std::vector<size_t> owner(n + 1), refs(n + 1), pair(n, n), pending;
    std::vector<bool> omit(n), needed(n, true), copy_private(n), byte_private(n), propagate(n);
    std::unordered_map<size_t, std::unordered_map<std::string, Operand>> arguments;
    std::unordered_set<size_t> direct_arithmetic, direct_not, direct_trunc, dead_count;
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
    // A mutable string can occupy an integer VM slot. Find transfers before
    // liveness optimizations so an apparently dead write still releases it.
    const std::unordered_set<std::string_view> heap_functions{
        "malloc", "calloc", "realloc", "strdup", "inttostr", "realtostr", "copy", "insert", "delete", "delete_str"
    };
    const auto writable_pointer = [&](const std::string &key) {
        if (!vars.contains(key) || !key.starts_with(name + ".") || arrays.contains(key)) return false;
        const auto &var = vars.at(key);
        return var.type == VarType::VAR_POINTER || var.type == VarType::VAR_INTEGER ||
            (var.type == VarType::VAR_STRING && var.var_value.buffer_size == 0 && written.contains(key));
    };
    const auto named_slot = [&](const std::string &key, std::string_view prefix) {
        return key.starts_with(name + ".") && std::string_view(key).substr(name.size() + 1).starts_with(prefix);
    };
    const auto return_slot = slot("arg0");
    const auto return_moves = native::pointer_return_moves(inc, name, [&](const auto &label) {
        return label_targets.contains(label);
    });
    const auto return_storage = [&](const std::string &key) {
        return key == slot("rax") || named_slot(key, "__funcret_");
    };
    const bool indirect_heap_result = !direct_results && std::any_of(inc.begin(), inc.end(), [&](const auto &ins) {
        return ins.instruction == INVOKE && heap_functions.contains(ins.op1.op);
    });
    std::unordered_set<std::string> heap_temps, heap_slots;
    for (size_t i = 0; i < n; ++i) {
        const auto &ins = inc[i];
        if (ins.instruction != ALLOC && ins.instruction != REALLOC && ins.instruction != RETURN) continue;
        const auto key = slot(ins.op1.op);
        if (!writable_pointer(key) || !named_slot(key, "_tmpptr")) continue;
        if (ins.instruction != RETURN || indirect_heap_result || (i && inc[i - 1].instruction == INVOKE &&
                                         heap_functions.contains(inc[i - 1].op1.op)))
            heap_temps.insert(key);
    }
    for (bool changed = true; changed;) {
        changed = false;
        for (size_t i = 0; i < n; ++i) {
            const auto &ins = inc[i];
            if (ins.instruction != MOV) continue;
            const auto dest = slot(ins.op1.op), source = slot(ins.op2.op);
            if (dest == source || !writable_pointer(dest)) continue;
            if (source == return_slot) {
                if (return_moves.capture[i] && heap_slots.contains(return_slot)) {
                    changed |= heap_temps.insert(dest).second;
                    changed |= heap_slots.insert(dest).second;
                }
                continue;
            }
            if (dest == return_slot && !return_moves.publish[i]) continue;
            const bool returning = return_moves.publish[i] || named_slot(dest, "__funcret_");
            if (!heap_temps.contains(source) && !(returning && heap_slots.contains(source))) continue;
            changed |= heap_slots.insert(source).second;
            if (dest != slot("rax")) changed |= heap_slots.insert(dest).second;
            if (named_slot(dest, "_tmpptr")) changed |= heap_temps.insert(dest).second;
        }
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
        // The pointer result and its ownership byte cross the same call
        // boundary, even when other VM slots become C parameters or results.
        if (simple && !(key == return_slot && heap_slots.contains(key)) &&
            key.starts_with(name + ".") && uses.contains(key) && written.contains(key) && !escaped.contains(key) &&
            !arrays.contains(key) && var.type != VarType::VAR_STRING && var.type != VarType::VAR_EXTERN)
            scalars.push_back(key);
        else if (obj || uses.contains(key)) globals.insert(key);
    }

    struct Join {
        size_t end = 0;
        std::vector<std::string> parts, conversions;
        std::vector<std::string> part_slots;
        std::set<std::string> temps;
        std::string result;
    };
    std::unordered_map<size_t, Join> joins;
    /** Match the length-sum form before liveness so every scratch definition
     * can be checked against the live set at the end of its copy sequence. */
    std::unordered_map<size_t, size_t> flat_ends;
    if (simple && direct_results) {
        for (size_t i = 0; i < n; ++i) {
            if (inc[i].instruction != MOV || inc[i].op2.op != "1") continue;
            const auto &sum = inc[i].op1.op;
            std::set<std::string> scratch{sum};
            std::vector<std::string> parts, lengths;
            size_t j = i + 1;
            while (j + 2 < n && inc[j].instruction == INVOKE && inc[j].op1.op == "strlen" &&
                   inc[j + 1].instruction == RETURN && inc[j + 2].instruction == ADD &&
                   inc[j + 2].op1.op == sum && inc[j + 2].op2.op == inc[j + 1].op1.op &&
                   inc[j + 2].op3.op.empty() && scratch.insert(inc[j + 1].op1.op).second) {
                parts.push_back(inc[j].op2.op);
                lengths.push_back(inc[j + 1].op1.op);
                j += 3;
            }
            if (parts.size() < 2 || j + parts.size() >= n || inc[j].instruction != ALLOC ||
                inc[j].op2.op != "1" || inc[j].op3.op != sum) continue;
            Join join;
            join.result = inc[j].op1.op;
            if (!join.result.starts_with("_tmpptr") || heap_slots.contains(slot(join.result)) ||
                !vars.contains(slot(join.result)) ||
                getVariable(join.result).type != VarType::VAR_POINTER || escaped.contains(slot(join.result))) continue;
            join.temps.insert(join.result);
            for (size_t k = 0; k < parts.size(); ++k) {
                const auto &copy = inc[j + 1 + k];
                if (copy.instruction != INVOKE || copy.op1.op != (k ? "strncat" : "strncpy") ||
                    copy.op2.op != join.result || copy.op3.op != parts[k] || copy.vop.size() != 1 ||
                    copy.vop[0].op != lengths[k] || parts[k] == join.result || scratch.contains(parts[k])) break;
                join.parts.push_back(c_operand(*this, copy.op3));
                join.part_slots.push_back(slot(copy.op3.op));
            }
            join.end = j + 1 + parts.size();
            if (join.parts.size() != parts.size() ||
                std::any_of(scratch.begin(), scratch.end(), [&](const auto &key) {
                    return !vars.contains(slot(key)) || escaped.contains(slot(key)) ||
                        getVariable(key).type != VarType::VAR_INTEGER;
                })) continue;
            bool linear = true;
            for (size_t k = i + 1; k < join.end; ++k) linear &= !boundary(k);
            if (!linear) continue;
            for (size_t k = i; k < j; ++k) flat_ends[k] = join.end - 1;
            joins.emplace(i, std::move(join));
        }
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
            if (heap_slots.contains(slot(inc[i].op1.op))) continue;
            int64_t literal_value;
            if (def[i] && inc[i].instruction == MOV && !flat_ends.contains(i) &&
                (isVariable(inc[i].op2.op) || integer(inc[i].op2.op, literal_value)) &&
                getVariable(inc[i].op1.op).type == operand_type(*this, inc[i].op2) &&
                !escaped.contains(slot(inc[i].op2.op)) && !heap_slots.contains(slot(inc[i].op2.op)) && i + 1 < n) {
                const auto &dest = inc[i].op1.op;
                const auto &source = inc[i].op2.op;
                size_t j = i + 1;
                while (j < n && !boundary(j) && (inc[j].instruction == PUSH || inc[j].instruction == MOV) &&
                       (inc[j].instruction == PUSH || inc[j].op1.op != source) && inc[j].op1.op != dest && inc[j].op2.op != dest) ++j;
                if (j < n && !boundary(j) && (inc[j].instruction == INVOKE ||
                    (inc[j].instruction == CALL && destination(j) < n)) && !(in[j + 1] & def[i]) &&
                    !flat_ends.contains(j) && !(inc[j].instruction == INVOKE &&
                        (inc[j].op1.op == "strlen" || inc[j].op1.op == "copy" || inc[j].op1.op == "inttostr"))) {
                    const auto args = instruction_args(inc[j]);
                    if (inc[j].instruction == CALL || std::any_of(args.begin(), args.end(),
                        [&](const auto &arg){ return arg.op == dest; })) {
                        arguments[j][slot(dest)] = inc[i].op2;
                        if (inc[j].instruction == INVOKE) omit[i] = true;
                    }
                }
                const auto &op = inc[i + 1];
                if (!boundary(i + 1) && op.instruction >= ADD && op.instruction <= DIV &&
                    op.op1.op == dest && op.op2.op != dest && op.op3.op.empty() &&
                    getVariable(dest).type == VarType::VAR_INTEGER && !flat_ends.contains(i + 1))
                    direct_arithmetic.insert(i);
            }
            if (direct_comparisons && def[i] && i + 2 < n && inc[i].instruction == NOT && !boundary(i + 1) &&
                inc[i + 1].instruction == CMP && inc[i + 1].op1.op == inc[i].op1.op &&
                inc[i + 1].op2.op == "0" && (inc[i + 2].instruction == JE || inc[i + 2].instruction == JNE) &&
                !(after[i + 2] & def[i])) direct_not.insert(i);
            if (def[i] && i && i + 1 < n && inc[i - 1].instruction == INVOKE && inc[i - 1].op1.op == "trunc" &&
                inc[i].instruction == RETURN && inc[i + 1].instruction == TO_INT && !boundary(i) && !boundary(i + 1) &&
                inc[i + 1].op2.op == inc[i].op1.op && !(after[i + 1] & def[i])) direct_trunc.insert(i - 1);
            if (flat_ends.contains(i) && def[i]) needed[i] = (after[flat_ends.at(i)] & def[i]) != 0;
            if (i + 2 < n && inc[i].instruction == INVOKE && inc[i].op1.op == "copy") {
                if (i && def[i - 1] && i + 4 < n && !(after[i + 4] & def[i - 1])) dead_count.insert(i);
                if (def[i + 1]) copy_private[i] = !(after[i + 2] & def[i + 1]);
                if (i + 4 < n && def[i + 2]) byte_private[i] = !(after[i + 4] & def[i + 2]);
            }
            if (i + 1 < n && def[i] && inc[i].instruction == MOV && inc[i + 1].instruction == MOV &&
                !boundary(i + 1) && !heap_slots.contains(slot(inc[i + 1].op1.op)) &&
                inc[i].op1.op == inc[i + 1].op2.op && !(after[i + 1] & def[i]) &&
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
                    if (!fn.exits && ((raw == "rax" && vars.at(key).type == VarType::VAR_INTEGER) ||
                                      (raw == "xmm0" && vars.at(key).type == VarType::VAR_FLOAT)))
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
    for (const auto &[i, args] : arguments) {
        if (inc[i].instruction != CALL) continue;
        const auto &callee = info[owner[destination(i)]];
        for (const auto &[key, arg] : args) {
            if (!callee.parameters.contains(key) || heap_slots.contains(key)) continue;
            for (size_t j = i; j-- > 0;)
                if (slot(inc[j].op1.op) == key && inc[j].instruction == MOV) { omit[j] = true; break; }
        }
    }
    for (auto &fn : info)
        std::erase_if(fn.locals, [&](const auto &key){ return globals.contains(key); });
    for (size_t i = 0; simple && i < n; ++i) {
        if (inc[i].instruction != PUSH || omit[i]) continue;
        const auto key = slot(inc[i].op1.op);
        if (!info[owner[i]].locals.contains(key) && !info[owner[i]].parameters.contains(key)) continue;
        bool modified = false;
        for (size_t j = i + 1; j < pair[i]; ++j) {
            if (omit[j]) continue;
            if (inc[j].instruction == CALL && destination(j) < n) {
                const auto &callee = info[owner[destination(j)]];
                modified |= callee.result == key || callee.outputs.contains(key);
            }
            modified |= defines(inc[j].instruction) && slot(inc[j].op1.op) == key;
        }
        if (!modified) omit[i] = omit[pair[i]] = true;
    }
    for (const auto &key : scalars) {
        if (!globals.contains(key) || heap_slots.contains(key)) continue;
        const auto &refs = uses.at(key);
        const auto r = owner[refs.front()];
        if (std::all_of(refs.begin(), refs.end(), [&](size_t i){ return owner[i] == r; })) {
            info[r].persistent.insert(key);
            info[r].locals.insert(key);
            globals.erase(key);
        }
    }
    /** Match the Pascal string lowering as a complete sequence. Only private
     * compiler temporaries participate. Keep borrowed operands out of free(). */
    std::vector<std::set<std::string>> managed(info.size()), cleanup(info.size());
    std::erase_if(joins, [&](const auto &entry) {
        for (size_t j = entry.first; j < entry.second.end; ++j)
            if (flat_ends.contains(j) && defines(inc[j].instruction) && needed[j]) return true;
        return false;
    });
    const auto temporary = [&](const std::string &s) {
        return s.starts_with("_tmpptr") && vars.contains(slot(s)) && !heap_slots.contains(slot(s)) &&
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
            const auto flat = joins.find(i);
            if (flat == joins.end() && !invoke(i, "strlen") && !invoke(i, "inttostr")) continue;
            Join join;
            size_t j = i;
            if (flat != joins.end()) {
                join = std::move(flat->second);
                joins.erase(flat);
                j = join.end;
            }
            while (j < n && (j == i || !boundary(j))) {
                const bool convert = conversion(j);
                const auto k = j + (convert ? 2 : 0);
                if (!join_step(k) || (j != i && inc[k].op2.op != join.result)) break;
                const auto &right = inc[k + 2].op2.op;
                if (temporary(right) && !convert) break;
                if (j == i) {
                    join.parts.push_back(c_operand(*this, inc[k].op2));
                    join.part_slots.push_back(slot(inc[k].op2.op));
                }
                if (convert) {
                    if (inc[k].op2.op == right || join.temps.contains(inc[j].op2.op)) break;
                    join.temps.insert(right);
                    join.parts.push_back("mxv_part_" + std::to_string(join.conversions.size()));
                    join.part_slots.emplace_back();
                    join.conversions.push_back(c_operand(*this, inc[j].op2));
                } else {
                    join.parts.push_back(c_operand(*this, inc[k + 2].op2));
                    join.part_slots.push_back(slot(inc[k + 2].op2.op));
                }
                join.result = inc[k + 7].op1.op;
                join.temps.insert(join.result);
                j = k + 10;
                while (j < n && !boundary(j) && inc[j].instruction == FREE &&
                       join.temps.contains(inc[j].op1.op) && inc[j].op1.op != join.result)
                    ++j;
            }
            if (join.result.empty()) continue;
            const auto r = owner[i];
            bool safe = true;
            for (const auto &temp : join.temps) {
                const auto &references = uses.at(slot(temp));
                // These calls consume existing storage themselves. Leave
                // such temporaries on the ordinary lowering path.
                if (std::any_of(references.begin(), references.end(), [&](size_t use) {
                    return owner[use] == r && (inc[use].instruction == REALLOC ||
                        invoke(use, "realloc") || invoke(use, "release") ||
                        (use && inc[use].instruction == RETURN && invoke(use - 1, "realloc")));
                })) {
                    safe = false;
                    break;
                }
                for (auto use : references) {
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
            if (managed[r].contains(inc[i + 1].op1.op)) continue;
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
                    if ((dead_count.contains(i) || inc[i - 1].op1.op == inc[i + 4].op1.op) &&
                        inc[i - 1].op1.op != inc[i].op3.op &&
                        inc[i - 1].op1.op != inc[i].op2.op) omit[i - 1] = true;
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
            if (borrowed && !info[r].persistent.contains(slot(alias))) {
                owned_copies.insert(i);
                cleanup[r].insert("_copy_" + std::to_string(i));
            }
        }
    }
    /** Analyze the instructions which survive string lowering. A pointer used
     * as an opaque handle or writable destination retains its VM type. */
    std::vector<bool> absorbed(n);
    std::unordered_set<std::string> strings;
    for (const auto &[i, join] : joins) {
        std::fill(absorbed.begin() + i, absorbed.begin() + join.end, true);
        strings.insert(slot(join.result));
    }
    for (auto i : byte_tests) std::fill(absorbed.begin() + i, absorbed.begin() + i + 5, true);
    const auto heap_call = [&](size_t i) {
        return inc[i].instruction == INVOKE && heap_functions.contains(inc[i].op1.op);
    };
    // A temporary absorbed as a join operand can also receive an independent
    // allocation later in the same region, where FREE still uses its companion.
    for (size_t i = 0; i < n; ++i) {
        const auto &ins = inc[i];
        const auto r = owner[i];
        if (!omit[i] && !absorbed[i] && managed[r].contains(ins.op1.op) &&
            (ins.instruction == ALLOC || (ins.instruction == RETURN && i && heap_call(i - 1))))
            cleanup[r].insert(ins.op1.op);
    }
    for (const auto &[key, refs] : uses) {
        if (!simple || vars.at(key).type != VarType::VAR_POINTER || escaped.contains(key)) continue;
        bool text = strings.contains(key), safe = true;
        for (const auto &[i, join] : joins)
            text |= std::find(join.parts.begin(), join.parts.end(), c_name(key)) != join.parts.end();
        for (auto i : refs) {
            const auto &ins = inc[i];
            if (absorbed[i]) continue;
            if (ins.instruction == FREE && managed[owner[i]].contains(ins.op1.op)) continue;
            if (ins.instruction == MOV) {
                if (slot(ins.op1.op) == key && operand_type(*this, ins.op2) == VarType::VAR_STRING) text = true;
                continue;
            }
            if (ins.instruction == INVOKE) {
                const auto args = instruction_args(ins);
                std::string params;
                if (native_signatures.contains(ins.op1.op)) params = native_signatures.at(ins.op1.op).parameters;
                else if (ins.op1.op == "strlen") params = "const char *";
                std::istringstream list(params);
                for (const auto &arg : args) {
                    std::string param;
                    std::getline(list, param, ',');
                    if (slot(arg.op) != key) continue;
                    if (param.find("const char *") == std::string::npos) safe = false;
                    else text = true;
                }
                continue;
            }
            if (ins.instruction != CMP && ins.instruction != PUSH && ins.instruction != POP &&
                ins.instruction != PRINT && ins.instruction != RETURN) safe = false;
        }
        if (safe && text) strings.insert(key);
        if (!safe) strings.erase(key);
    }
    for (const auto &fn : info) {
        if (fn.exits || fn.outputs.size() != 1) continue;
        const auto &key = *fn.outputs.begin();
        if (vars.at(key).type != VarType::VAR_POINTER) continue;
        bool literal_result = true;
        for (auto i : uses.at(key)) {
            if (&info[owner[i]] != &fn || !defines(inc[i].instruction) || slot(inc[i].op1.op) != key) continue;
            literal_result &= inc[i].instruction == MOV && strings.contains(slot(inc[i].op2.op));
        }
        if (literal_result && !escaped.contains(key)) {
            for (auto i : uses.at(key))
                if (inc[i].instruction != MOV && inc[i].instruction != PUSH && inc[i].instruction != POP)
                    literal_result = false;
            if (literal_result) strings.insert(key);
        }
    }
    std::vector<std::unordered_map<std::string, std::string>> local_types(info.size());
    for (size_t r = 0; r < info.size(); ++r) {
        for (const auto &key : info[r].locals) {
            if (!temporary(key.substr(name.size() + 1)) || info[r].outputs.contains(key) ||
                info[r].parameters.contains(key) || info[r].result == key) continue;
            bool frees = false, borrowed = false, text = true;
            for (auto i : uses.at(key)) {
                if (owner[i] != r || absorbed[i] || omit[i]) continue;
                const auto &ins = inc[i];
                if (ins.instruction == FREE) frees |= !managed[r].contains(ins.op1.op);
                else if (ins.instruction == MOV) borrowed |= slot(ins.op1.op) == key;
                else if (ins.instruction == RETURN) {
                    if (!i || inc[i - 1].instruction != INVOKE || !native_signatures.contains(inc[i - 1].op1.op)) text = false;
                    else {
                        const std::string_view result = native_signatures.at(inc[i - 1].op1.op).result;
                        text &= result == "char *" || result == "const char *";
                        borrowed |= result == "const char *";
                    }
                } else if (ins.instruction == INVOKE) text &= invoke(i, "mxvk_console_print");
                else text = false;
            }
            if (text && !(frees && borrowed)) local_types[r][key] = frees ? "char *" : "const char *";
        }
    }
    const auto scalar_type = [&](const std::string &key) {
        return strings.contains(key) ? "const char *" : c_type(vars.at(key).type);
    };
    for (auto &fn : info) {
        if (!fn.exits && fn.result.empty() && fn.outputs.size() == 1) {
            const auto &key = *fn.outputs.begin();
            if (vars.at(key).type == VarType::VAR_POINTER) {
                fn.result = key;
                fn.outputs.clear();
            }
        }
    }
    for (const auto &key : scalars) {
        if (!globals.contains(key) || heap_slots.contains(key) || !named_slot(key, "_tmpptr")) continue;
        std::set<size_t> readers;
        for (auto i : uses.at(key)) {
            if (!absorbed[i] && !(inc[i].instruction == FREE && managed[owner[i]].contains(inc[i].op1.op)))
                readers.insert(owner[i]);
        }
        for (const auto &[i, join] : joins) {
            if (slot(join.result) == key || std::find(join.parts.begin(), join.parts.end(), c_name(key)) != join.parts.end())
                readers.insert(owner[i]);
        }
        if (readers.size() == 1 && std::all_of(info.begin(), info.end(), [&](const auto &fn) {
            return !fn.parameters.contains(key) && !fn.outputs.contains(key) && fn.result != key;
        })) {
            globals.erase(key);
            info[*readers.begin()].locals.insert(key);
        }
    }
    std::vector<std::vector<size_t>> predecessors(n + 1);
    for (size_t i = 0; i < n; ++i) {
        const auto op = inc[i].instruction;
        if (branch(op)) predecessors[destination(i)].push_back(i);
        if (op != JMP && op != RET && op != DONE && op != EXIT)
            predecessors[i + 1].push_back(i);
    }
    /** Walk all incoming paths. A cycle is safe only if every entry path
     * supplies the fact and no instruction in the cycle invalidates it. */
    const auto established = [&](size_t point, auto proves, auto kills) {
        std::vector<size_t> pending{point};
        std::unordered_set<size_t> seen;
        while (!pending.empty()) {
            const auto j = pending.back();
            pending.pop_back();
            if (!seen.insert(j).second) continue;
            if (entries.contains(j) || predecessors[j].empty()) return false;
            for (auto pred : predecessors[j]) {
                if (proves(pred, j)) continue;
                if (kills(pred)) return false;
                pending.push_back(pred);
            }
        }
        return true;
    };
    /** Lift a complete constant initialization when the first internal call
     * initializes the array before any caller or callee can observe it. */
    std::unordered_map<std::string, std::vector<int64_t>> initializers;
    for (const auto &[key, count] : arrays) {
        if (!simple) continue;
        std::vector<int64_t> values(count);
        size_t first = n, stores = 0;
        for (auto i : uses.at(key)) {
            if (inc[i].instruction != STORE) continue;
            int64_t offset, value;
            if (first == n) first = i;
            if (i != first + stores || stores >= count || !integer(inc[i].op3.op, offset) ||
                offset != static_cast<int64_t>(stores) || !integer(inc[i].op1.op, value)) break;
            values[stores++] = value;
        }
        if (stores != count || std::count_if(uses.at(key).begin(), uses.at(key).end(),
            [&](size_t i){ return inc[i].instruction == STORE; }) != static_cast<ptrdiff_t>(count)) continue;
        const auto r = owner[first];
        bool valid = true;
        for (size_t k = 1; k < count; ++k) valid &= !boundary(first + k);
        for (size_t i = 0; valid && i < n; ++i) {
            if (owner[i] != 0) { valid = false; break; }
            if (inc[i].instruction == CALL && destination(i) < n) {
                valid = owner[destination(i)] == r;
                break;
            }
            if (branch(inc[i].instruction) || inc[i].instruction == LOAD || inc[i].instruction == RET)
                valid = false;
        }
        std::vector<bool> reads(info.size());
        for (auto i : uses.at(key)) if (inc[i].instruction == LOAD) reads[owner[i]] = true;
        for (bool changed = true; changed;) {
            changed = false;
            for (size_t f = 0; f < info.size(); ++f)
                for (auto dest : info[f].callees)
                    if (reads[owner[dest]] && !reads[f]) changed = reads[f] = true;
        }
        for (size_t i = regions[r].front(); valid && i < n && owner[i] == r; ++i) {
            if (inc[i].instruction == RET || (inc[i].instruction == LOAD && slot(inc[i].op2.op) == key) ||
                (inc[i].instruction == CALL && destination(i) < n && reads[owner[destination(i)]]))
                valid = established(i, [&](size_t j, size_t){ return j == first + count - 1; },
                    [](size_t){ return false; });
        }
        if (valid) {
            initializers.emplace(key, std::move(values));
            std::fill(omit.begin() + first, omit.begin() + first + count, true);
        }
    }
    /** A private string slot with writes and no reads has no observable value. */
    if (simple) {
        for (const auto &[key, variable] : vars) {
            if ((variable.type != VarType::VAR_POINTER && variable.type != VarType::VAR_STRING) ||
                heap_slots.contains(key) || !uses.contains(key) || escaped.contains(key)) continue;
            const auto &references = uses.at(key);
            if (std::all_of(references.begin(), references.end(), [&](size_t i) {
                return inc[i].instruction == MOV && slot(inc[i].op1.op) == key;
            })) {
                for (auto i : references) omit[i] = true;
                globals.erase(key);
                for (auto &fn : info) fn.locals.erase(key);
            }
        }
    }
    std::vector<std::set<std::string>> local_owners(info.size());
    std::set<std::string> global_owners;
    for (const auto &key : heap_slots) {
        if (globals.contains(key)) global_owners.insert(key);
        for (size_t r = 0; r < info.size(); ++r)
            if (info[r].locals.contains(key) || info[r].parameters.contains(key))
                local_owners[r].insert(key);
    }
    const auto heap_flag = [&](const std::string &key) {
        return c_name(getMangledName(key)) + "_heap_owned";
    };
    for (const auto &[name, variable] : vars) {
        const auto symbol = c_name(getMangledName(name));
        if (!globals.contains(name)) continue;
        if (global_owners.contains(name)) out << "static int " << heap_flag(name) << " = 0;\n";
        if (arrays.contains(name)) {
            out << (initializers.contains(name) ? "static const int64_t " : "static int64_t ")
                << symbol << "[" << arrays.at(name) << "]";
            if (initializers.contains(name)) {
                const auto &values = initializers.at(name);
                out << " = {";
                for (size_t k = 0; k < values.size(); ++k) out << (k ? ", " : "") << c_integer(values[k]);
                out << "}";
            }
            out << ";\n";
            continue;
        }
        const auto storage = obj ? "" : "static ";
        const auto readonly = !obj && !written.contains(name) && !escaped.contains(name);
        if (variable.type == VarType::VAR_STRING && variable.var_value.buffer_size > 0)
            out << storage << "char " << symbol << "[" << variable.var_value.buffer_size << "] = "
                << c_string(variable.var_value.str_value) << ";\n";
        else if (variable.type == VarType::VAR_STRING)
            out << storage << (readonly ? "const char " : "char *") << symbol << (readonly ? "[] = " : " = ") << c_string(variable.var_value.str_value) << ";\n";
        else if (variable.type == VarType::VAR_FLOAT)
            out << storage << (readonly ? "const double " : "double ") << symbol << " = " << variable.var_value.float_value << ";\n";
        else if (variable.type == VarType::VAR_POINTER || variable.type == VarType::VAR_EXTERN)
            out << storage << scalar_type(name) << symbol << " = NULL;\n";
        else if (variable.type == VarType::VAR_BYTE)
            out << storage << "uint8_t " << symbol << " = " << c_integer(variable.var_value.int_value) << ";\n";
        else
            out << storage << (readonly ? "const int64_t " : "int64_t ") << symbol << " = " << c_integer(variable.var_value.int_value) << ";\n";
    }

    std::unordered_map<size_t, std::string> lengths;
    for (auto test : byte_tests) {
        const auto &text = inc[test].op2.op;
        for (size_t i = regions[owner[test]].front(); i + 2 < test; ++i) {
            if (!invoke(i, "strlen") || inc[i].op2.op != text || inc[i + 1].instruction != RETURN ||
                inc[i + 2].instruction != MOV || inc[i + 2].op2.op != inc[i + 1].op1.op ||
                !straight(i, i + 3) || omit[i + 2]) continue;
            const auto &key = inc[i + 2].op1.op;
            if (!vars.contains(slot(key)) || getVariable(key).type != VarType::VAR_INTEGER ||
                escaped.contains(slot(key)) || escaped.contains(slot(text))) continue;
            if (established(test, [&](size_t j, size_t){ return j == i + 2; }, [&](size_t j) {
                const auto &ins = inc[j];
                return (defines(ins.instruction) && (ins.op1.op == text || ins.op1.op == key)) ||
                    ins.instruction == STORE || ins.instruction == STRING_PRINT || ins.instruction == FREE ||
                    ins.instruction == REALLOC || ins.instruction == GETLINE || ins.instruction == CALL ||
                    (ins.instruction == MOV && operand_type(*this, ins.op1) == VarType::VAR_STRING) ||
                    (ins.instruction == INVOKE && !invoke(j, "strlen") && !invoke(j, "copy") &&
                     !invoke(j, "mxvk_console_text_equal"));
            })) lengths[test] = c_operand(*this, inc[i + 2].op1);
        }
    }
    if (std::any_of(inc.begin(), inc.end(), [&](const auto &ins) {
        return (ins.instruction == ADD || ins.instruction == SUB || ins.instruction == MUL || ins.instruction == NEG) &&
            operand_type(*this, ins.op1) == VarType::VAR_INTEGER;
    }))
        out << "static inline int64_t mxv_signed(uint64_t bits) {\n"
               "    return bits <= INT64_MAX ? (int64_t)bits : -1 - (int64_t)(UINT64_MAX - bits);\n}\n";
    if (!joins.empty())
        out << R"(
static char *mxv_replace_owned(char **owner, char *value) {
    free(*owner);
    *owner = value;
    return value;
}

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
    const bool indirect_ownership = !direct_results && std::any_of(inc.begin(), inc.end(), [&](const auto &ins) {
        return ins.instruction == RETURN && heap_slots.contains(slot(ins.op1.op));
    });
    if (indirect_ownership) out << "static int mxv_rax_heap_owned = 0;\n";
    if (std::any_of(inc.begin(), inc.end(), [&](const auto &instruction) {
        return instruction.op1.op.starts_with("IDX_OOB_") ||
            instruction.op1.op.starts_with("IDX_OK_");
    }))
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
            params += std::string(scalar_type(key)) + " " + symbol;
            args += symbol;
        }
        for (const auto &key : fn.outputs) {
            if (!params.empty()) {
                params += ", ";
                args += ", ";
            }
            const auto symbol = c_name(getMangledName(key));
            params += std::string(scalar_type(key)) + " *out_" + symbol;
            args += "&" + symbol;
        }
        if (region.size() > 1) params += ", size_t entry";
        fn.signature = simple && fn.leaf && limit - first <= 128 ? "static inline " : "static ";
        fn.signature += status ? "int " : fn.result.empty() ? "void " : std::string(scalar_type(fn.result)) + " ";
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

    const auto tracks = [&](size_t r, const std::string &key) {
        return local_owners[r].contains(key) || global_owners.contains(key);
    };
    const auto release = [&](const std::string &key) {
        const auto symbol = c_name(getMangledName(key));
        const auto flag = heap_flag(key);
        out << "if (" << flag << ") {\n"
            << "    free((void *)(uintptr_t)" << symbol << ");\n"
            << "    " << symbol << " = 0;\n"
            << "    " << flag << " = 0;\n"
            << "}\n";
    };
    const auto cleanup_locals = [&](size_t r, bool returning) {
        for (const auto &temp : cleanup[r]) out << "free(mxv_owned" << temp << ");\n";
        for (const auto &key : local_owners[r])
            if (!returning || (key != info[r].result && !info[r].outputs.contains(key))) release(key);
    };
    const auto needs_cleanup = [&](size_t r) { return !cleanup[r].empty() || !local_owners[r].empty(); };
    const auto status_return = [&](size_t r) {
        return !needs_cleanup(r) ? std::string("return 1;") : "goto mxv_cleanup_" + std::to_string(r) + ";";
    };
    const auto close_region = [&](size_t r) {
        if (info[r].exits && needs_cleanup(r)) {
            out << "mxv_cleanup_" << r << ": ;\n";
            cleanup_locals(r, false);
            out << "return 1;\n";
        }
        out << "}\n";
    };

    auto jump = [&](const Instruction &instruction, const std::string &condition) {
        const auto it = label_targets.find(instruction.op1.op);
        if (it == label_targets.end())
            throw mx::Exception("C backend: unknown jump label: " + instruction.op1.op);
        if (condition != "1" && instruction.instruction != JMP)
            out << "if (" << condition << ") ";
        if (it->second >= inc.size())
            out << status_return(owner[&instruction - inc.data()]) << "\n";
        else
            out << "goto " << target(it->second) << ";\n";
    };

    struct IndexRange { std::string key; int64_t maximum; size_t successor; };
    std::unordered_map<size_t, IndexRange> ranges;
    std::unordered_map<std::string, std::vector<bool>> modified_by;
    const auto modifies = [&](size_t i, const std::string &key) {
        const auto &ins = inc[i];
        if (ins.instruction == POP && native_stack && omit[i]) return false;
        if (defines(ins.instruction) && slot(ins.op1.op) == key) return true;
        if (ins.instruction != CALL) return false;
        if (destination(i) == n) return obj || !vars.contains(key);
        if (!modified_by.contains(key)) {
            auto &modified = modified_by[key];
            modified.resize(info.size());
            for (auto use : uses.at(key))
                if (defines(inc[use].instruction) && slot(inc[use].op1.op) == key) modified[owner[use]] = true;
            for (bool changed = true; changed;) {
                changed = false;
                for (size_t r = 0; r < info.size(); ++r)
                    for (auto dest : info[r].callees)
                        if (modified[owner[dest]] && !modified[r]) changed = modified[r] = true;
            }
        }
        return bool(modified_by.at(key)[owner[destination(i)]]);
    };
    if (simple) {
        for (size_t i = 1; i + 2 < n; ++i) {
            const auto &cmp = inc[i];
            int64_t limit, initial;
            if (cmp.instruction != CMP || inc[i + 1].instruction != JG || boundary(i + 1) ||
                !integer(cmp.op2.op, limit) || limit < 0 || limit == std::numeric_limits<int64_t>::max() ||
                inc[i - 1].instruction != MOV || inc[i - 1].op1.op != cmp.op1.op ||
                !integer(inc[i - 1].op2.op, initial) || initial < 0 || predecessors[i].size() != 2 ||
                entries.contains(i) || escaped.contains(slot(cmp.op1.op)) || !vars.contains(slot(cmp.op1.op)) ||
                getVariable(cmp.op1.op).type != VarType::VAR_INTEGER) continue;
            const auto latch = predecessors[i].back();
            if (destination(i + 1) <= latch || latch <= i + 2 || inc[latch].instruction != JMP || destination(latch) != i ||
                inc[latch - 1].instruction != ADD || inc[latch - 1].op1.op != cmp.op1.op ||
                inc[latch - 1].op2.op != "1" || !inc[latch - 1].op3.op.empty() || boundary(latch)) continue;
            const auto key = slot(cmp.op1.op);
            if (established(latch - 1, [&](size_t j, size_t next){ return j == i + 1 && next == i + 2; },
                [&](size_t j){ return modifies(j, key); }))
                ranges[i + 1] = {key, limit, i + 2};
        }
    }
    /** Reuse integer arithmetic chains only when every path from the first
     * evaluation preserves all inputs. Cache the value before scratch reuse. */
    std::map<std::vector<std::string>, size_t> evaluated;
    std::unordered_map<size_t, size_t> cache_at, reuse_at, expression_end;
    for (size_t i = 0; i < n; ++i) {
        if (!direct_arithmetic.contains(i) || omit[i] || absorbed[i]) continue;
        const auto &dst = inc[i].op1.op;
        const auto &src = inc[i].op2.op;
        if (dst == src || escaped.contains(slot(dst))) continue;
        std::vector<std::string> signature{src};
        std::set<std::string> inputs;
        if (isVariable(src)) inputs.insert(slot(src));
        size_t j = i + 1;
        for (; j < n && !boundary(j) && !omit[j] && inc[j].instruction >= ADD && inc[j].instruction <= DIV &&
             inc[j].op1.op == dst && inc[j].op2.op != dst && inc[j].op3.op.empty() &&
             operand_type(*this, inc[j].op2) == VarType::VAR_INTEGER; ++j) {
            signature.push_back(std::to_string(inc[j].instruction));
            signature.push_back(inc[j].op2.op);
            if (isVariable(inc[j].op2.op)) inputs.insert(slot(inc[j].op2.op));
        }
        if (j < i + 4 || std::any_of(inputs.begin(), inputs.end(),
            [&](const auto &key){ return !vars.contains(key) || escaped.contains(key); })) continue;
        if (evaluated.contains(signature)) {
            const auto prev = evaluated.at(signature);
            const auto last = expression_end.at(prev);
            if (owner[i] == owner[prev] && established(i, [&](size_t k, size_t){ return k == last; },
                [&](size_t k) {
                    return std::any_of(inputs.begin(), inputs.end(), [&](const auto &key){ return modifies(k, key); });
                })) {
                reuse_at[i] = prev;
                cache_at[last] = prev;
                expression_end[i] = j - 1;
                continue;
            }
        }
        expression_end[i] = j - 1;
        evaluated[signature] = i;
    }
    std::unordered_map<std::string, int64_t> checked;
    struct CachedLoad { std::string array, index, result; };
    std::vector<CachedLoad> loads;
    /** A dense dispatch with identical assignment destinations in every arm
     * can share a guarded table lookup. The unmatched value falls through. */
    const auto emit_mapping = [&](size_t first, size_t arms) -> size_t {
        if (!simple || arms >= n || inc[arms].instruction != JMP || boundary(arms)) return 0;
        const auto end = destination(arms);
        const auto count = (arms - first) / 2;
        if (end > n || end <= arms + 1 || (end - arms - 1) % count) return 0;
        const auto stride = (end - arms - 1) / count;
        if (stride < 2) return 0;
        for (size_t row = 0; row < count; ++row) {
            const auto start = arms + 1 + row * stride;
            if (inc[first + row * 2].op2.op != std::to_string(row) ||
                destination(first + row * 2 + 1) != start || refs[start] != 1 || entries.contains(start) ||
                inc[start + stride - 1].instruction != JMP || destination(start + stride - 1) != end) return 0;
            for (size_t col = 0; col + 1 < stride; ++col) {
                const auto &mov = inc[start + col];
                if (mov.instruction != MOV || mov.op1.op != inc[arms + 1 + col].op1.op ||
                    !vars.contains(slot(mov.op1.op)) || heap_slots.contains(slot(mov.op1.op)) ||
                    (col && boundary(start + col)) ||
                    mov.op1.op == inc[first].op1.op) return 0;
                int64_t number;
                if (getVariable(mov.op1.op).type == VarType::VAR_INTEGER && integer(mov.op2.op, number)) continue;
                if (!strings.contains(slot(mov.op1.op)) || !vars.contains(slot(mov.op2.op)) ||
                    getVariable(mov.op2.op).type != VarType::VAR_STRING || written.contains(slot(mov.op2.op)) ||
                    escaped.contains(slot(mov.op2.op)) || getVariable(mov.op2.op).var_value.buffer_size) return 0;
            }
            if (boundary(start + stride - 1)) return 0;
        }
        const auto index = c_operand(*this, inc[first].op1);
        out << "if ((uint64_t)" << index << " < " << count << ") {\n";
        for (size_t col = 0; col + 1 < stride; ++col) {
            const auto &dst = inc[arms + 1 + col].op1;
            const auto table = "mxv_table_" + std::to_string(first) + "_" + std::to_string(col);
            out << (strings.contains(slot(dst.op)) ? "static const char *const " : "static const int64_t ")
                << table << "[] = {";
            for (size_t row = 0; row < count; ++row)
                out << (row ? ", " : "") << c_operand(*this, inc[arms + 1 + row * stride + col].op2);
            out << "};\n" << c_operand(*this, dst) << " = " << table << "[" << index << "];\n";
        }
        out << "}\n";
        return end;
    };
    size_t next_region = 0;
    for (size_t index = 0; index < inc.size(); ++index) {
        const auto &instruction = inc[index];
        if (next_region < regions.size() && regions[next_region].front() == index) {
            if (next_region != 0) close_region(next_region - 1);
            const auto &region = regions[next_region++];
            const auto &fn = info[next_region - 1];
            out << "\n" << fn.signature << " {\n";
            for (const auto &[last, first] : cache_at)
                if (owner[first] == next_region - 1) out << "int64_t mxv_expr_" << first << ";\n";
            for (const auto &temp : cleanup[next_region - 1])
                out << "char *mxv_owned" << temp << " = NULL;\n";
            for (const auto &key : local_owners[next_region - 1])
                out << "int " << heap_flag(key) << " = 0;\n";
            for (const auto &key : fn.locals) {
                const auto &var = vars.at(key);
                if (fn.persistent.contains(key)) out << "static ";
                const auto &types = local_types[next_region - 1];
                out << (types.contains(key) ? types.at(key) : scalar_type(key)) << " " << c_name(getMangledName(key)) << " = ";
                if ((index == 0 || fn.persistent.contains(key)) && var.type == VarType::VAR_FLOAT) out << var.var_value.float_value;
                else if ((index == 0 || fn.persistent.contains(key)) && (var.type == VarType::VAR_INTEGER || var.type == VarType::VAR_BYTE))
                    out << c_integer(var.var_value.int_value);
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
        if (direct_arithmetic.contains(index) || boundary(index) || instruction.instruction == CALL || instruction.instruction == INVOKE ||
            instruction.instruction == STORE || propagate[index])
            loads.clear();
        else if (defines(instruction.instruction)) {
            const auto key = slot(instruction.op1.op);
            std::erase_if(loads, [&](const auto &load){ return load.index == key || load.result == key; });
        }
        if (reuse_at.contains(index)) {
            out << c_operand(*this, instruction.op1) << " = mxv_expr_" << reuse_at.at(index) << ";\n";
            index = expression_end.at(index);
            checked.clear();
            loads.clear();
            continue;
        }
        if (direct_not.contains(index)) {
            jump(inc[index + 2], c_operand(*this, instruction.op1) +
                (inc[index + 2].instruction == JE ? " != 0" : " == 0"));
            index += 2;
            continue;
        }
        if (direct_trunc.contains(index) && direct_results) {
            out << c_operand(*this, inc[index + 2].op1) << " = (int64_t)" << c_operand(*this, instruction.op2) << ";\n";
            index += 2;
            checked.clear();
            continue;
        }
        if (byte_tests.contains(index)) {
            const auto line = c_operand(*this, instruction.op2);
            const auto pos = c_operand(*this, instruction.op3);
            out << c_operand(*this, inc[index + 4].op1) << " = " << line << " && " << pos << " > 0 && (uint64_t)"
                << pos << " <= " << (lengths.contains(index) ? "(uint64_t)" + lengths.at(index) : "strlen(" + line + ")") << " && ((const unsigned char *)" << line << ")[" << pos
                << " - 1] == (unsigned char)" << c_operand(*this, inc[index + 3].op3) << "[0];\n";
            index += 4;
            checked.clear();
            continue;
        }
        if (owned_copies.contains(index)) {
            out << "free(mxv_owned_copy_" << index << ");\n";
        }
        if (const auto it = joins.find(index); it != joins.end()) {
            const auto &join = it->second;
            out << "{\n";
            for (size_t k = 0; k < join.conversions.size(); ++k)
                out << "char *mxv_part_" << k << " = inttostr(" << join.conversions[k] << ");\n";
            out << "const char *mxv_parts[] = {";
            for (size_t k = 0; k < join.parts.size(); ++k) {
                const auto &source = join.part_slots[k];
                const bool integer_storage = vars.contains(source)
                    ? (local_types[r].contains(source) ? local_types[r].at(source) : scalar_type(source)) == "int64_t"
                    : !source.empty() && isVariable(source) && getVariable(source).type == VarType::VAR_INTEGER;
                out << (k ? ", " : "") << (integer_storage ? "(const char *)(uintptr_t)" : "") << join.parts[k];
            }
            out << "};\nsize_t mxv_lengths[" << join.parts.size() << "];\n"
                << c_name(getMangledName(join.result)) << " = mxv_replace_owned(&mxv_owned" << join.result
                << ", mxv_join(mxv_parts, mxv_lengths, " << join.parts.size() << "));\n";
            for (size_t k = 0; k < join.conversions.size(); ++k) out << "free(mxv_part_" << k << ");\n";
            out << "}\n";
            index = join.end - 1;
            checked.clear();
            continue;
        }
        if (instruction.instruction == FREE && managed[r].contains(instruction.op1.op)) {
            size_t next = index + 1;
            while (next < n && !boundary(next) && (omit[next] ||
                   (inc[next].instruction == FREE && managed[r].contains(inc[next].op1.op)))) ++next;
            if (next < n && inc[next].instruction == RET) continue;
            if (cleanup[r].contains(instruction.op1.op))
                out << "free(mxv_owned" << instruction.op1.op << "); mxv_owned" << instruction.op1.op << " = NULL;\n";
            continue;
        }
        if (boundary(index)) checked.clear();
        if (omit[index]) continue;
        if (instruction.instruction == CALL || instruction.instruction == INVOKE || instruction.instruction == STORE) {
            std::erase_if(checked, [&](const auto &item){ return !simple || escaped.contains(item.first) || !vars.contains(item.first) || modifies(index, item.first); });
        }
        if (defines(instruction.instruction)) checked.erase(slot(instruction.op1.op));
        const auto dst = [&] { return c_name(getMangledName(instruction.op1.op)); };
        const auto value = [&](const Operand &operand, VarType type = VarType::VAR_INTEGER) {
            if (!obj && operand.op.starts_with("real_const_") &&
                isVariable(operand.op) && getVariable(operand.op).type == VarType::VAR_FLOAT &&
                !written.contains(slot(operand.op)) && !escaped.contains(slot(operand.op))) {
                std::ostringstream literal;
                literal << std::showpoint
                        << std::setprecision(std::numeric_limits<double>::max_digits10)
                        << getVariable(operand.op).var_value.float_value;
                return literal.str();
            }
            return c_operand(*this, operand, type);
        };
        const auto key = slot(instruction.op1.op);
        const auto dest_owned = tracks(r, key);
        const auto storage_type = [&](const std::string &target) {
            const auto &types = local_types[r];
            return types.contains(target) ? types.at(target) : scalar_type(target);
        };
        const auto convert_pointer = [&](const std::string &target, const std::string &expr) {
            return "(" + storage_type(target) + ")(uintptr_t)" + expr;
        };
        const auto start_assignment = [&](const std::string &target) {
            if (tracks(r, target)) out << "{ " << storage_type(target) << " mxv_new = ";
            else out << c_name(getMangledName(target)) << " = ";
        };
        const auto finish_assignment = [&](const std::string &target, std::string_view owned, bool preserve_alias = false) {
            if (!tracks(r, target)) return;
            const auto symbol = c_name(getMangledName(target));
            if (preserve_alias)
                out << "if (!" << heap_flag(target) << " || (uintptr_t)" << symbol << " != (uintptr_t)mxv_new) {\n";
            release(target);
            out << symbol << " = mxv_new;\n" << heap_flag(target) << " = " << owned << ";\n";
            if (preserve_alias) out << "}\n";
            out << "}\n";
        };
        const auto format_value = [&](const Operand &operand) {
            auto expression = value(operand, VarType::VAR_STRING);
            if (isVariable(operand.op) && getVariable(operand.op).type != VarType::VAR_STRING)
                return "(const char *)(uintptr_t)" + expression;
            return expression;
        };
        const auto static_format = [&](const Operand &format) -> std::optional<std::set<size_t>> {
            const auto format_key = slot(format.op);
            if (vars.contains(format_key) && !written.contains(format_key) && !escaped.contains(format_key) &&
                vars.at(format_key).type == VarType::VAR_STRING)
                return printf_strings(vars.at(format_key).var_value.str_value);
            if (format.op.size() >= 2 && format.op.front() == '"' && format.op.back() == '"')
                return printf_strings(std::string_view(format.op).substr(1, format.op.size() - 2));
            return std::nullopt;
        };
        const auto print_arg = [&](const Operand &arg, const std::optional<std::set<size_t>> &strings, size_t pos) {
            const auto type = operand_type(*this, arg);
            const bool text = strings ? strings->contains(pos) : heap_slots.contains(slot(arg.op));
            if (text && (type == VarType::VAR_INTEGER || type == VarType::VAR_POINTER))
                return "(const char *)(uintptr_t)" + value(arg, type);
            return value(arg, type);
        };
        switch (instruction.instruction) {
        case MOV: {
            const auto source = slot(instruction.op2.op);
            const bool returning = return_moves.publish[index] || named_slot(key, "__funcret_") ||
                (key == slot("rax") && local_owners[r].contains(source));
            const bool transfer = tracks(r, source) && (source == return_slot
                ? return_moves.capture[index]
                : (key != return_slot || returning) && (heap_temps.contains(source) || returning));
            if (dest_owned && source == key) break;
            if (dest_owned || (transfer && return_storage(key))) {
                const auto type = operand_type(*this, instruction.op2);
                const auto expr = value(instruction.op2, type);
                start_assignment(key);
                if (vars.at(key).type == VarType::VAR_INTEGER &&
                    (type == VarType::VAR_INTEGER || type == VarType::VAR_FLOAT || type == VarType::VAR_BYTE))
                    out << "(int64_t)" << expr;
                else
                    out << convert_pointer(key, expr);
                out << ";\n";
                finish_assignment(key, transfer ? heap_flag(source) : "0", isVariable(instruction.op2.op));
                if (transfer) {
                    checked.erase(source);
                    loads.clear();
                    out << "if (" << heap_flag(source) << ") {\n"
                        << "    " << heap_flag(source) << " = 0;\n"
                        << "    " << value(instruction.op2) << " = "
                        << (type == VarType::VAR_INTEGER ? "0" : "NULL") << ";\n}\n";
                }
                break;
            }
            if (direct_arithmetic.contains(index)) {
                const auto &next = inc[++index];
                const char op = next.instruction == ADD ? '+' : next.instruction == SUB ? '-' : next.instruction == MUL ? '*' : '/';
                if (op != '/' && operand_type(*this, next.op2) == VarType::VAR_INTEGER)
                    out << dst() << " = mxv_signed((uint64_t)(" << value(instruction.op2) << ") " << op
                        << " (uint64_t)(" << value(next.op2) << "));\n";
                else
                    out << dst() << " = (int64_t)(" << value(instruction.op2) << ") " << op << " " << value(next.op2) << ";\n";
                break;
            }
            if (propagate[index] && !omit[index + 1] && !direct_arithmetic.contains(index + 1)) {
                out << value(inc[index + 1].op1) << " = " << value(instruction.op2) << ";\n";
                checked.erase(slot(inc[++index].op1.op));
                break;
            }
            const auto type = getVariable(instruction.op1.op).type;
            const auto &destination = getVariable(instruction.op1.op);
            const auto source_type = operand_type(*this, instruction.op2);
            const auto source_key = slot(instruction.op2.op);
            const std::string source_storage = vars.contains(source_key)
                ? (local_types[r].contains(source_key) ? local_types[r].at(source_key) : scalar_type(source_key))
                : c_type(source_type);
            const std::string target_storage = vars.contains(key) ? storage_type(key) : c_type(type);
            const bool source_pointer = source_storage.find('*') != std::string::npos;
            const bool target_pointer = target_storage.find('*') != std::string::npos;
            if ((strings.contains(slot(instruction.op1.op)) || local_types[r].contains(slot(instruction.op1.op))) &&
                (operand_type(*this, instruction.op2) == VarType::VAR_STRING ||
                 operand_type(*this, instruction.op2) == VarType::VAR_POINTER) && source_pointer)
                out << dst() << " = " << value(instruction.op2) << ";\n";
            else if (type == source_type && target_storage == source_storage &&
                     (type == VarType::VAR_INTEGER || type == VarType::VAR_FLOAT))
                out << dst() << " = " << value(instruction.op2, type) << ";\n";
            else if (type == VarType::VAR_STRING && destination.var_value.buffer_size > 0)
                out << "mxvm_strncpy(" << dst() << ", " << value(instruction.op2, type) << ", " << destination.var_value.buffer_size - 1
                    << ");\n";
            else {
                out << dst() << " = (" << target_storage << ")";
                if ((target_storage == "int64_t" && source_pointer) ||
                    (target_pointer && source_storage == "int64_t"))
                    out << "(uintptr_t)";
                out << value(instruction.op2, type) << ";\n";
            }
            break;
        }
        case ADD: case SUB: case MUL: case DIV: case MOD: {
            const auto type = getVariable(instruction.op1.op).type;
            const bool pointer_math = type == VarType::VAR_POINTER || type == VarType::VAR_EXTERN;
            const auto lhs = instruction.op3.op.empty() ? value(instruction.op1, type) : value(instruction.op2, type);
            const auto rhs = instruction.op3.op.empty() ? value(instruction.op2, type) : value(instruction.op3, type);
            const char *op = instruction.instruction == ADD ? "+" : instruction.instruction == SUB ? "-" :
                             instruction.instruction == MUL ? "*" : instruction.instruction == DIV ? "/" : "%";
            start_assignment(key);
            if (pointer_math)
                out << "(void *)(uintptr_t)((uintptr_t)" << lhs << op << "(uintptr_t)" << rhs << ");\n";
            else if (type == VarType::VAR_INTEGER && instruction.instruction <= MUL &&
                     operand_type(*this, instruction.op2) == VarType::VAR_INTEGER &&
                     (instruction.op3.op.empty() || operand_type(*this, instruction.op3) == VarType::VAR_INTEGER))
                out << "mxv_signed((uint64_t)(" << lhs << ") " << op << " (uint64_t)(" << rhs << "));\n";
            else
                out << "(" << c_type(type) << ")((" << lhs << ")" << op << "(" << rhs << "));\n";
            finish_assignment(key, "0");
            break;
        }
        case AND: case OR: case XOR: {
            const char *op = instruction.instruction == AND ? "&" : instruction.instruction == OR ? "|" : "^";
            const auto lhs = instruction.op3.op.empty() ? value(instruction.op1) : value(instruction.op2);
            const auto rhs = instruction.op3.op.empty() ? value(instruction.op2) : value(instruction.op3);
            start_assignment(key);
            out << lhs << op << rhs << ";\n";
            finish_assignment(key, "0");
            break;
        }
        case NEG:
            start_assignment(key);
            if (getVariable(instruction.op1.op).type == VarType::VAR_INTEGER)
                out << "mxv_signed(UINT64_C(0) - (uint64_t)" << dst() << ");\n";
            else out << "-" << value(instruction.op1, getVariable(instruction.op1.op).type) << ";\n";
            finish_assignment(key, "0");
            break;
        case NOT:
            start_assignment(key);
            out << "!" << value(instruction.op1) << ";\n";
            finish_assignment(key, "0");
            break;
        case CMP: case FCMP: {
            const auto type = (operand_type(*this, instruction.op1) == VarType::VAR_FLOAT || operand_type(*this, instruction.op2) == VarType::VAR_FLOAT) ? VarType::VAR_FLOAT : VarType::VAR_INTEGER;
            // Compare pointer bits as VM words, including when the other
            // operand is an integer or the null literal.
            const auto comparable = [&](const Operand &operand) {
                const auto kind = operand_type(*this, operand);
                if (kind == VarType::VAR_POINTER || kind == VarType::VAR_STRING || kind == VarType::VAR_EXTERN)
                    return "(int64_t)(intptr_t)" + value(operand, type);
                return value(operand, type);
            };
            if (direct_comparisons) {
                if (index + 1 < inc.size()) {
                    const auto &branch = inc[index + 1];
                    if (const auto op = comparison(branch.instruction)) {
                        const auto i = index;
                        const auto &x = instruction.op1.op;
                        const auto &y = instruction.op2.op;
                        const auto test = comparable(instruction.op1) + " " + op + " " + comparable(instruction.op2);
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
                            const auto key = slot(x);
                            const bool proven = simple && vars.contains(key) && !escaped.contains(key) &&
                                established(i, [&](size_t j, size_t next) {
                                    const auto fact = ranges.find(j);
                                    return fact != ranges.end() && fact->second.successor == next &&
                                        fact->second.key == key && fact->second.maximum <= b;
                                }, [&](size_t j){ return modifies(j, key); });
                            if (!proven && (!checked.contains(key) || checked.at(key) > b)) {
                                out << "if (MXV_BOUNDS_CHECK && (uint64_t)" << value(instruction.op1)
                                    << " > UINT64_C(" << b << ")) { *flags = 1; " << status_return(r) << " }\n";
                            }
                            checked[key] = b;
                            ranges[i + 3] = {key, b, i + 5};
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
                                if (const auto end = emit_mapping(i, j)) {
                                    index = end - 1;
                                    checked.clear();
                                    loads.clear();
                                    break;
                                }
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
                            const auto predicate = [&](size_t k) {
                                std::string op = comparison(inc[k + 1].instruction);
                                const bool negate = invert && k == i && type == VarType::VAR_FLOAT;
                                if (invert && !negate) {
                                    if (op == "==") op = "!=";
                                    else if (op == "!=") op = "==";
                                    else if (op == "<") op = ">=";
                                    else if (op == "<=") op = ">";
                                    else if (op == ">") op = "<=";
                                    else op = "<";
                                }
                                return (negate ? "!(" : "(") + comparable(inc[k].op1) + " " + op + " " +
                                    comparable(inc[k].op2) + ")";
                            };
                            out << value(inc[m].op1) << " = " << predicate(i);
                            if (two)
                                out << (invert ? " && " : " || ") << predicate(i + 2);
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
            out << "flags->zero = (" << comparable(instruction.op1) << " == " << comparable(instruction.op2) << ");\n"
                << "flags->less = (" << comparable(instruction.op1) << " < " << comparable(instruction.op2) << ");\n"
                << "flags->greater = (" << comparable(instruction.op1) << " > " << comparable(instruction.op2) << ");\n";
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
            out << status_return(r) << "\n";
            break;
        case DONE: out << status_return(r) << "\n"; break;
        case RET:
            for (const auto &key : fn.outputs) {
                const auto sym = c_name(getMangledName(key));
                out << "*out_" << sym << " = " << sym << ";\n";
            }
            cleanup_locals(r, true);
            if (!fn.result.empty()) out << "return " << c_name(getMangledName(fn.result)) << ";\n";
            else out << (fn.exits || !simple ? "return 0;\n" : "return;\n");
            break;
        case CALL: {
            if (global_owners.contains(return_slot)) release(return_slot);
            const auto it = label_targets.find(instruction.op1.op);
            if (it == label_targets.end()) {
                if (instruction.op1.op.find('.') == std::string::npos)
                    throw mx::Exception("C backend: unknown call label: " + instruction.op1.op);
                out << c_name(instruction.op1.op) << "();\n";
            } else {
                const auto dest = it->second;
                auto call = calls.at(dest);
                if (arguments.contains(index) && dest < n) {
                    size_t pos = call.find('(') + 1;
                    for (const auto &key : info[owner[dest]].parameters) {
                        const auto symbol = c_name(getMangledName(key));
                        pos = call.find(symbol, pos);
                        if (arguments.at(index).contains(key)) {
                            const auto arg = value(arguments.at(index).at(key));
                            call.replace(pos, symbol.size(), arg);
                            pos += arg.size();
                        } else pos += symbol.size();
                    }
                }
                if (dest == n || !simple || info[owner[dest]].exits)
                    out << "if (" << call << ") " << status_return(r) << "\n";
                else {
                    const auto &result = info[owner[dest]].result;
                    if (!result.empty()) out << c_name(getMangledName(result)) << " = ";
                    out << call << ";\n";
                }
            }
            break;
        }
        case ALLOC: {
            if (arrays.contains(slot(instruction.op1.op))) break;
            const auto element_size = instruction.op2.op.empty() ? "8" : value(instruction.op2);
            const auto count = instruction.op3.op.empty() ? "1" : value(instruction.op3);
            start_assignment(key);
            if (getVariable(instruction.op1.op).type == VarType::VAR_INTEGER) out << "(int64_t)(uintptr_t)";
            const bool managed_allocation = managed[r].contains(instruction.op1.op);
            if (managed_allocation) out << "mxv_replace_owned(&mxv_owned" << instruction.op1.op << ", ";
            out << "calloc((size_t)" << count << ", (size_t)" << element_size << ")"
                << (managed_allocation ? ");\n" : ";\n");
            finish_assignment(key, "1");
            break;
        }
        case REALLOC: {
            const auto count = instruction.op3.op.empty() ? "1" : value(instruction.op3);
            if (dest_owned) {
                const auto bytes = value(instruction.op2) + " * " + count;
                out << "{ size_t mxv_size = (size_t)(" << bytes << ");\n"
                    << "if (mxv_size == 0) {\n";
                release(key);
                out << dst() << " = 0;\n} else {\n"
                    << "void *mxv_new = realloc(" << heap_flag(key) << " ? (void *)(uintptr_t)"
                    << dst() << " : NULL, mxv_size);\n"
                    << "if (mxv_new) { " << dst() << " = " << convert_pointer(key, "mxv_new")
                    << "; " << heap_flag(key) << " = 1; }\n}\n}\n";
                break;
            }
            out << dst() << " = realloc(" << value(instruction.op1, VarType::VAR_POINTER) << ", (size_t)(" << value(instruction.op2) << " * " << count << "));\n";
            break;
        }
        case FREE:
            if (dest_owned) {
                release(key);
                out << dst() << " = 0;\n";
            } else if (!arrays.contains(key)) out << "free(" << value(instruction.op1, VarType::VAR_POINTER) << ");\n";
            break;
        case LOAD: {
            if (dest_owned) out << "{ " << storage_type(key) << " mxv_loaded;\n";
            const auto dest = dest_owned ? "mxv_loaded" : dst();
            const auto complete = [&] {
                if (dest_owned) {
                    release(key);
                    out << dst() << " = mxv_loaded;\n}\n";
                }
            };
            const auto index = instruction.op3.op.empty() ? "0" : value(instruction.op3);
            if (arrays.contains(slot(instruction.op2.op))) {
                const auto array = slot(instruction.op2.op), subscript = slot(instruction.op3.op);
                const auto found = std::find_if(loads.begin(), loads.end(), [&](const auto &load){
                    return load.array == array && load.index == subscript;
                });
                if (found != loads.end()) out << dest << " = " << c_name(getMangledName(found->result)) << ";\n";
                else {
                    out << dest << " = " << value(instruction.op2) << "[" << index << "];\n";
                    const auto result = slot(instruction.op1.op);
                    if (!dest_owned && result != subscript && vars.contains(result) && !escaped.contains(result))
                        loads.push_back({array, subscript, result});
                }
                complete();
                break;
            }
            const auto stride = instruction.vop.empty() || instruction.vop.front().op.empty() ? "8" : value(instruction.vop.front());
            out << "memcpy(&" << dest << ", (const unsigned char *)" << value(instruction.op2, VarType::VAR_POINTER)
                << " + (size_t)(" << index << ") * (size_t)(" << stride << "), sizeof(" << dest << "));\n";
            complete();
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
            start_assignment(key);
            if (type == VarType::VAR_POINTER || type == VarType::VAR_EXTERN)
                out << "(void *)&" << value(instruction.op2) << ";\n";
            else
                out << "(" << c_type(type) << ")(uintptr_t)&" << value(instruction.op2) << ";\n";
            finish_assignment(key, "0");
            break;
        }
        case PUSH: {
            if (native_stack) {
                out << "{ " << (strings.contains(slot(instruction.op1.op)) ? "const char *" : c_type(operand_type(*this, instruction.op1))) << " mxv_saved_" << index << " = " << dst() << ";\n";
                break;
            }
            const auto type = operand_type(*this, instruction.op1);
            if (type == VarType::VAR_FLOAT) out << "mxv_stack[mxv_sp++].f = " << value(instruction.op1, type) << ";\n";
            else if (type == VarType::VAR_POINTER || type == VarType::VAR_EXTERN || type == VarType::VAR_STRING) out << "mxv_stack[mxv_sp++].p = (void *)(uintptr_t)" << value(instruction.op1, type) << ";\n";
            else out << "mxv_stack[mxv_sp++].i = " << value(instruction.op1, type) << ";\n";
            break;
        }
        case POP: {
            if (native_stack) {
                start_assignment(key);
                out << "mxv_saved_" << pair[index] << ";\n";
                finish_assignment(key, "0", true);
                out << "}\n";
                break;
            }
            const auto type = getVariable(instruction.op1.op).type;
            start_assignment(key);
            if (type == VarType::VAR_FLOAT) out << "mxv_stack[--mxv_sp].f;\n";
            else if (type == VarType::VAR_POINTER || type == VarType::VAR_EXTERN || type == VarType::VAR_STRING) out << "(" << c_type(type) << ")mxv_stack[--mxv_sp].p;\n";
            else out << "(" << c_type(type) << ")mxv_stack[--mxv_sp].i;\n";
            finish_assignment(key, "0", true);
            break;
        }
        case STACK_SUB: out << "mxv_sp += (size_t)" << value(instruction.op1) << ";\n"; break;
        case STACK_LOAD: {
            const auto type = getVariable(instruction.op1.op).type;
            const auto slot = "mxv_stack[(size_t)" + value(instruction.op2) + "]";
            start_assignment(key);
            if (type == VarType::VAR_FLOAT) out << slot << ".f;\n";
            else if (type == VarType::VAR_POINTER || type == VarType::VAR_EXTERN || type == VarType::VAR_STRING) out << "(" << c_type(type) << ")" << slot << ".p;\n";
            else out << "(" << c_type(type) << ")" << slot << ".i;\n";
            finish_assignment(key, "0", true);
            break;
        }
        case STACK_STORE: {
            const auto type = operand_type(*this, instruction.op1);
            const auto slot = "mxv_stack[(size_t)" + value(instruction.op2) + "]";
            if (type == VarType::VAR_FLOAT) out << slot << ".f = " << value(instruction.op1, type) << ";\n";
            else if (type == VarType::VAR_POINTER || type == VarType::VAR_EXTERN || type == VarType::VAR_STRING) out << slot << ".p = (void *)(uintptr_t)" << value(instruction.op1, type) << ";\n";
            else out << slot << ".i = " << value(instruction.op1, type) << ";\n";
            break;
        }
        case TO_INT:
            start_assignment(key);
            if (operand_type(*this, instruction.op2) == VarType::VAR_STRING)
                out << "strtoll(" << value(instruction.op2, VarType::VAR_STRING) << ", NULL, 0);\n";
            else
                out << "(int64_t)" << value(instruction.op2, VarType::VAR_FLOAT) << ";\n";
            finish_assignment(key, "0");
            break;
        case TO_FLOAT: {
            const auto type = getVariable(instruction.op1.op).type;
            start_assignment(key);
            if (type == VarType::VAR_POINTER || type == VarType::VAR_EXTERN)
                out << "(void *)(uintptr_t)(double)" << value(instruction.op2) << ";\n";
            else
                if (operand_type(*this, instruction.op2) == VarType::VAR_STRING)
                    out << "(" << c_type(type) << ")strtod(" << value(instruction.op2, VarType::VAR_STRING) << ", NULL);\n";
                else
                    out << "(" << c_type(type) << ")(double)" << value(instruction.op2) << ";\n";
            finish_assignment(key, "0");
            break;
        }
        case GETLINE: {
            const auto &destination = getVariable(instruction.op1.op);
            out << "{ char mxv_line[4096]; if (fgets(mxv_line, sizeof(mxv_line), stdin)) { size_t mxv_k = 0; while (mxv_line[mxv_k] != 0 && mxv_line[mxv_k] != '\\n') ++mxv_k; mxv_line[mxv_k] = 0; ";
            if (destination.type == VarType::VAR_STRING && destination.var_value.buffer_size > 0)
                out << "mxvm_strncpy(" << dst() << ", mxv_line, " << destination.var_value.buffer_size - 1 << ");";
            else {
                if (dest_owned) {
                    release(key);
                    out << "char *mxv_new_line = malloc(strlen(mxv_line) + 1); "
                        << "if (mxv_new_line) memcpy(mxv_new_line, mxv_line, strlen(mxv_line) + 1); "
                        << dst() << " = " << convert_pointer(key, "mxv_new_line") << "; "
                        << heap_flag(key) << " = 1;";
                } else {
                    out << dst() << " = malloc(strlen(mxv_line) + 1); if (" << dst() << ") memcpy(" << dst()
                        << ", mxv_line, strlen(mxv_line) + 1);";
                }
            }
            out << " } }\n";
            break;
        }
        case PRINT: {
            const auto args = instruction_args(instruction);
            const auto format = format_value(instruction.op1);
            const auto literal = [&](const std::string &key, const std::string &text) {
                return !obj && vars.contains(slot(key)) && !written.contains(slot(key)) && !escaped.contains(slot(key)) &&
                    getVariable(key).type == VarType::VAR_STRING && getVariable(key).var_value.buffer_size == 0 &&
                    getVariable(key).var_value.str_value == text;
            };
            const auto string_arg = [&](const Operand &arg) {
                const auto type = operand_type(*this, arg);
                return type == VarType::VAR_STRING || type == VarType::VAR_POINTER;
            };
            if (index + 2 < n && !boundary(index + 1) && !boundary(index + 2) &&
                literal(instruction.op1.op, "%s") && args.size() == 1 && string_arg(args[0]) &&
                inc[index + 1].instruction == PRINT && literal(inc[index + 1].op1.op, "%s") &&
                instruction_args(inc[index + 1]).size() == 1 && string_arg(inc[index + 1].op2) && inc[index + 2].instruction == PRINT &&
                instruction_args(inc[index + 2]).empty() && literal(inc[index + 2].op1.op, "\n")) {
                out << "printf(\"%s%s\\n\", (const char *)(uintptr_t)" << value(args[0]) << ", (const char *)(uintptr_t)"
                    << value(inc[index + 1].op2) << ");\n";
                index += 2;
            } else if (args.size() == 1 && (operand_type(*this, args.front()) == VarType::VAR_STRING ||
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
                const auto types = static_format(instruction.op1);
                for (size_t i = 0; i < args.size(); ++i) out << ", " << print_arg(args[i], types, i);
                out << ");\n";
            }
            break;
        }
        case STRING_PRINT: {
            const auto dest = value(instruction.op1, VarType::VAR_STRING);
            const auto format = format_value(instruction.op2);
            const auto buffer_size = getVariable(instruction.op1.op).var_value.buffer_size;
            out << "snprintf(" << dest << ", " << (buffer_size ? std::to_string(buffer_size) : "4096") << ", " << format;
            const auto types = static_format(instruction.op2);
            size_t i = 0;
            if (!instruction.op3.op.empty()) out << ", " << print_arg(instruction.op3, types, i++);
            for (const auto &operand : instruction.vop)
                if (!operand.op.empty()) out << ", " << print_arg(operand, types, i++);
            out << ");\n";
            break;
        }
        case INVOKE: {
            const auto args = instruction_args(instruction);
            const auto &function = instruction.op1.op;
            if (function == "release" && args.size() == 1 && tracks(r, slot(args[0].op))) {
                release(slot(args[0].op));
                if (!direct_results) out << "mxv_rax_i = 0;\n";
                if (indirect_ownership) out << "mxv_rax_heap_owned = 0;\n";
                break;
            }
            if (function == "realloc" && args.size() == 2 && tracks(r, slot(args[0].op))) {
                const auto source = slot(args[0].op);
                const auto arg = value(args[0]);
                out << "{ size_t mxv_size = (size_t)" << value(args[1]) << ";\n"
                    << "void *mxv_resized = NULL;\n"
                    << "if (!mxv_size) {\n";
                release(source);
                out << "} else {\n"
                    << "mxv_resized = realloc(" << heap_flag(source) << " ? (void *)(uintptr_t)"
                    << arg << " : NULL, mxv_size);\n"
                    << "if (mxv_resized) { " << arg << " = 0; " << heap_flag(source) << " = 0; }\n}\n";
                if (direct_results && index + 1 < n && inc[index + 1].instruction == RETURN) {
                    const auto result = slot(inc[++index].op1.op);
                    if (source == result) out << "if (mxv_resized) {\n";
                    start_assignment(result);
                    out << convert_pointer(result, "mxv_resized") << ";\n";
                    finish_assignment(result, "mxv_resized != NULL");
                    if (source == result) out << "}\n";
                } else if (!direct_results) {
                    out << "mxv_rax_i = (int64_t)(uintptr_t)mxv_resized;\n";
                    if (indirect_ownership) out << "mxv_rax_heap_owned = mxv_resized != NULL;\n";
                } else {
                    out << "free(mxv_resized);\n";
                }
                out << "}\n";
                break;
            }
            const auto native = native_signatures.find(function);
            const auto symbol = native != native_signatures.end() && native->second.link_name
                ? native->second.link_name : function == "abs" ? "llabs"
                : function == "strncpy" ? "mxvm_strncpy"
                : function == "strncat" ? "mxvm_strncat" : function;
            const auto return_slot = native != native_signatures.end() ? native->second.return_slot
                : c_math_functions.contains(function) ? "f" : c_library_results.at(function);
            // MXVM can save a C pointer result in an integer temporary before
            // moving the same bits into a pointer variable.
            std::string result_key;
            bool managed_result = false;
            if (direct_results) {
                if (index + 1 < n && inc[index + 1].instruction == RETURN) {
                    const auto &dest = inc[++index].op1.op;
                    result_key = slot(dest);
                    checked.erase(result_key);
                    const auto type = getVariable(dest).type;
                    const bool ptr = type == VarType::VAR_POINTER || type == VarType::VAR_EXTERN || type == VarType::VAR_STRING;
                    start_assignment(result_key);
                    if (owned_copies.contains(index - 1)) out << "mxv_owned_copy_" << index - 1 << " = ";
                    managed_result = heap_call(index - 1) && managed[r].contains(dest);
                    if (managed_result) out << "mxv_replace_owned(&mxv_owned" << dest << ", ";
                    else if (!(ptr && return_slot && *return_slot == 'p' &&
                        (local_types[r].contains(slot(dest)) || strings.contains(slot(dest)) ||
                         (native != native_signatures.end() && std::string_view(native->second.result) == "char *")))) {
                        out << "(" << c_type(type) << ")";
                        if (ptr || (return_slot && *return_slot == 'p')) out << "(uintptr_t)";
                    }
                } else out << "(void)";
            } else if (return_slot && *return_slot == 'p')
                out << "mxv_rax_i = (int64_t)(intptr_t)";
            else if (return_slot)
                out << "mxv_rax_" << return_slot << " = ";
            const auto arg_values = arguments.find(static_cast<size_t>(&instruction - inc.data()));
            const size_t format_at = function == "printf" ? 0 : function == "fprintf" ? 1 :
                function == "snprintf" ? 2 : args.size();
            const auto format_types = format_at < args.size() ? static_format(args[format_at]) : std::nullopt;
            std::istringstream parameters(native == native_signatures.end() ? "" : native->second.parameters);
            out << symbol << "(";
            for (size_t arg = 0; arg < args.size(); ++arg) {
                if (arg)
                    out << ", ";
                std::string parameter;
                std::getline(parameters, parameter, ',');
                const auto begin = parameter.find_first_not_of(" (");
                const auto end = parameter.find_first_of(" )", begin);
                const auto kind = begin == std::string::npos ? "" : parameter.substr(begin, end - begin);
                const auto key = slot(args[arg].op);
                const bool forwarded = arg_values != arguments.end() && arg_values->second.contains(key);
                const auto &source = forwarded ? arg_values->second.at(key) : args[arg];
                int64_t number;
                if (parameter.find('*') == std::string::npos &&
                    (kind == "int" || kind == "float" || (kind == "long" && parameter.find("long long") == std::string::npos)) &&
                    (!integer(source.op, number) || number < -32767 || number > 32767))
                    out << "(" << kind << ")";
                else if (forwarded && !isVariable(source.op) && native == native_signatures.end()) out << "(int64_t)";
                if (arg > format_at) {
                    out << print_arg(source, format_types, arg - format_at - 1);
                } else {
                    const bool text = parameter.find("char *") != std::string::npos ||
                        ((function == "strlen" || function == "puts") && arg == 0) ||
                        ((function == "strncpy" || function == "strncat" || function == "strcmp" ||
                          function == "strncmp") && arg < 2) || arg == format_at;
                    // VM pointers may be carried in integer or void-pointer
                    // slots. Native text APIs still need an explicit cast at
                    // the ABI boundary: C accepts void * conversions, but
                    // em++ compiles these generated .c files as C++, where
                    // strlen/strncpy reject an untyped void pointer.
                    const auto source_type = operand_type(*this, source);
                    if (text && (source_type == VarType::VAR_INTEGER ||
                                 source_type == VarType::VAR_POINTER ||
                                 source_type == VarType::VAR_EXTERN))
                        out << (parameter.find("const char *") != std::string::npos ||
                                function == "strlen" || function == "puts" || arg == format_at ||
                                arg == 1 || function == "strcmp" || function == "strncmp"
                            ? "(const char *)(uintptr_t)" : "(char *)(uintptr_t)");
                    out << value(source);
                }
            }
            out << (managed_result ? "));\n" : ");\n");
            if (!result_key.empty())
                finish_assignment(result_key, heap_functions.contains(function) ? "1" : "0");
            if (indirect_ownership)
                out << "mxv_rax_heap_owned = " << (heap_functions.contains(function) ? 1 : 0) << ";\n";
            if (!direct_results && !return_slot)
                out << "mxv_rax_i = 0;\n";
            break;
        }
        case RETURN: {
            const auto type = getVariable(instruction.op1.op).type;
            start_assignment(key);
            if (type == VarType::VAR_POINTER || type == VarType::VAR_STRING || type == VarType::VAR_EXTERN)
                out << convert_pointer(key, "mxv_rax_i") << ";\n";
            else
                out << "mxv_rax_" << (type == VarType::VAR_FLOAT ? "f" : "i") << ";\n";
            finish_assignment(key, indirect_ownership ? "mxv_rax_heap_owned" : "0");
            if (indirect_ownership) out << "mxv_rax_heap_owned = 0;\n";
            break;
        }
        default:
            throw mx::Exception("C backend: unsupported instruction " + std::to_string(static_cast<unsigned>(instruction.instruction)));
        }
        if (cache_at.contains(index))
            out << "mxv_expr_" << cache_at.at(index) << " = " << c_operand(*this, inc[index].op1) << ";\n";
    }
    if (!inc.empty()) {
        const auto last = inc.back().instruction;
        if (last != RET && last != DONE && last != EXIT && last != JMP)
            out << status_return(owner[n - 1]) << "\n";
        close_region(owner[n - 1]);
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
        for (const auto &key : global_owners) release(key);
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
    const auto identifiers = [](const std::string &line, auto use) {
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
            use(line.substr(start, i - start), start);
        }
    };
    for (std::string line; std::getline(lines, line);) {
        if (line.starts_with("static ") && line.ends_with(" {")) ++function;
        source.push_back(line);
        scope.push_back(function);
        if (line.starts_with("#include ")) continue;
        identifiers(line, [&](const auto &token, size_t start) {
            if (!token.starts_with("mxv")) { ++counts[token]; return; }
            ++counts[token];
            ++counts[std::to_string(function) + token];
            if (token.starts_with("mxv_label_") && start) referenced.insert(token);
        });
    }
    for (size_t i = 0; i + 4 < source.size(); ++i) {
        const auto first = source[i].find("goto mxv_label_");
        if (!source[i].starts_with("if (") || first == std::string::npos ||
            !source[i + 1].starts_with("goto mxv_label_") ||
            !source[i + 2].starts_with("mxv_label_") ||
            !source[i + 3].starts_with("goto mxv_label_") ||
            source[i + 4] != source[i + 1].substr(5, source[i + 1].size() - 6) + ": ;") continue;
        const auto label = source[i].substr(first + 5, source[i].size() - first - 6);
        if (source[i + 2] != label + ": ;" || counts[label] != 2) continue;
        source[i].replace(first, std::string::npos, source[i + 3]);
        source[i + 1].clear();
        source[i + 2].clear();
        source[i + 3].clear();
    }
    std::unordered_set<std::string> emitted;
    std::ostringstream body;
    for (size_t i = 0; i < source.size(); ++i) {
        const auto &line = source[i];
        if (line.starts_with("#include ")) continue;
        if (line.starts_with("extern ") && line.ends_with(");")) {
            const auto open = line.find('(');
            const auto space = line.rfind(' ', open);
            const auto symbol = line.substr(space + 1, open - space - 1);
            if (counts[symbol] == 1) continue;
        }
        if ((line.starts_with("static inline int64_t mxv_signed(") && counts["mxv_signed"] == 1) ||
            (line.starts_with("static int mxv_printf(") && counts["mxv_printf"] == 1) ||
            (line.starts_with("static char *mxvm_strncpy(") && counts["mxvm_strncpy"] == 1) ||
            (line.starts_with("static char *mxvm_strncat(") && counts["mxvm_strncat"] == 1)) {
            while (i < source.size() && source[i] != "}") ++i;
            continue;
        }
        if (line.starts_with("mxv_label_") && line.ends_with(": ;") &&
            !referenced.contains(line.substr(0, line.size() - 3))) continue;
        if ((line == "static int64_t mxv_rax_i;" && counts["mxv_rax_i"] == 1) ||
            (line == "static double mxv_rax_f;" && counts["mxv_rax_f"] == 1)) continue;
        const bool local = simple && (line.starts_with("int64_t ") || line.starts_with("uint8_t ") ||
            line.starts_with("double ") || line.starts_with("char * ") || line.starts_with("const char * ") || line.starts_with("void * "));
        if (local || line.starts_with("static ")) {
            const auto pos = line.find("mxv_");
            if (pos != std::string::npos && line.find(" = ") != std::string::npos && !line.ends_with("{")) {
                const auto token = line.substr(pos, line.find_first_of(" [", pos) - pos);
                if (counts[(local ? std::to_string(scope[i]) : "") + token] == 1) continue;
            }
        }
        identifiers(line, [&](const auto &token, size_t){ emitted.insert(token); });
        body << line << '\n';
    }
    const auto uses_any = [&](std::initializer_list<const char *> names) {
        return std::any_of(names.begin(), names.end(), [&](const char *name){ return emitted.contains(name); });
    };
    if (uses_any({"int64_t", "uint64_t", "uint8_t", "intptr_t", "uintptr_t", "SIZE_MAX", "INT64_MAX",
                  "INT64_MIN", "UINT64_C", "UINT64_MAX"})) output << "#include <stdint.h>\n";
    if (uses_any({"NULL", "size_t"})) output << "#include <stddef.h>\n";
    if (uses_any({"FILE", "stdin", "stdout", "stderr", "fopen", "fclose", "fgetc", "fgets", "ferror", "feof",
                  "fflush", "rewind", "clearerr", "perror", "printf", "snprintf", "vprintf", "fprintf", "fseek",
                  "ftell", "fread", "fwrite", "remove", "rename", "puts", "putchar", "fputs", "fputc"}))
        output << "#include <stdio.h>\n";
    if (uses_any({"free", "malloc", "realloc", "calloc", "exit", "abort", "rand", "srand", "system", "getenv",
                  "llabs", "atoi", "atol", "atoll", "atof", "strtoll", "strtod"})) output << "#include <stdlib.h>\n";
    if (uses_any({"strlen", "strcmp", "strncmp", "strcspn", "strdup", "strncpy", "strncat", "memcmp", "memcpy",
                  "memset", "memmove"})) output << "#include <string.h>\n";
    if (std::any_of(c_math_functions.begin(), c_math_functions.end(), [&](const auto &key){ return emitted.contains(key); }))
        output << "#include <math.h>\n";
    if (uses_any({"isalpha", "isdigit", "isspace", "toupper", "tolower"})) output << "#include <ctype.h>\n";
    if (emitted.contains("time")) output << "#include <time.h>\n";
    if (emitted.contains("va_list")) output << "#include <stdarg.h>\n";
    output << body.str();
}

} // namespace mxvm
