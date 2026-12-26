/**
 * @file string.cpp
 * @brief String module C++ runtime bindings for the MXVM interpreter
 * @author Jared Bruni
 */
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "mx_string.h"
#include "../native_call.hpp"
#include <string>

using mxvm::native::call_c;
using mxvm::native::call_c_variadic;

static std::string_view getStringFromVar(mxvm::Program *program, const std::string &varName) {
    if (!program->isVariable(varName)) {
        throw mx::Exception("Argument must be a variable, got: " + varName);
    }
    mxvm::Variable &var = program->getVariable(varName);
    if (var.type == mxvm::VarType::VAR_STRING) {
        return var.var_value.str_value;
    }
    if (var.type == mxvm::VarType::VAR_POINTER) {
        mxvm::except_assert("Pointer argument '" + varName + "' is null", var.var_value.ptr_value != nullptr);
        return static_cast<const char *>(var.var_value.ptr_value);
    }
    throw mx::Exception("Argument '" + varName + "' must be a string or pointer variable.");
}

static inline bool isStringLike(mxvm::Variable &v) {
    return v.type == mxvm::VarType::VAR_STRING || v.type == mxvm::VarType::VAR_POINTER;
}
static inline const char *asReadPtr(mxvm::Variable &v) {
    if (v.type == mxvm::VarType::VAR_POINTER) {
        mxvm::except_assert("null pointer", v.var_value.ptr_value != nullptr);
        return reinterpret_cast<const char *>(v.var_value.ptr_value);
    }
    return v.var_value.str_value.c_str();
}

static void mxvm_string_snprintf(mxvm::Program *program, const mxvm::native::Operands &operand) {
    if (operand.size() < 4) {
        throw mx::Exception("snprintf requires at least destination, size, format, and one argument.");
    }
    const std::string &dest_var = operand[0].op;
    int64_t n = operand[1].op_value;
    const std::string &fmt_var = operand[2].op;

    if (!program->isVariable(dest_var) || !program->isVariable(fmt_var)) {
        throw mx::Exception("snprintf destination: " + dest_var + " and format: " + fmt_var + " must be variables.");
    }

    if (program->isVariable(operand[1].op)) {
        mxvm::Variable &iv = program->getVariable(operand[1].op);
        n = iv.var_value.int_value;
    }

    mxvm::except_assert("snprintf size is zero", n != 0);
    mxvm::Variable &dest = program->getVariable(dest_var);
    mxvm::Variable &fmt = program->getVariable(fmt_var);

    if (fmt.type != mxvm::VarType::VAR_STRING) {
        throw mx::Exception("snprintf format must be a string variable.");
    }

    std::ostringstream oss;
    size_t argIndex = 3;
    const char *format = fmt.var_value.str_value.c_str();
    char buffer[4096];

    for (size_t i = 0; i < fmt.var_value.str_value.length(); ++i) {
        if (format[i] == '%' && i + 1 < fmt.var_value.str_value.length()) {
            size_t start = i;
            size_t j = i + 1;
            while (j < fmt.var_value.str_value.length() &&
                   (format[j] == '-' || format[j] == '+' || format[j] == ' ' || format[j] == '#' || format[j] == '0' ||
                    (format[j] >= '0' && format[j] <= '9') || format[j] == '.' ||
                    format[j] == 'l' || format[j] == 'h' || format[j] == 'z' || format[j] == 'j' || format[j] == 't')) {
                ++j;
            }
            if (j < fmt.var_value.str_value.length() && format[j] == '%') {
                oss << '%';
                i = j;
                continue;
            }
            if (j >= fmt.var_value.str_value.length())
                break;
            if (!std::isalpha(format[j])) {
                oss << format[i];
                continue;
            }
            std::string spec(format + start, format + j + 1);
            if (argIndex < operand.size()) {
                const std::string &arg_var = operand[argIndex++].op;
                if (!program->isVariable(arg_var)) {
                    throw mx::Exception("snprintf argument must be a variable.");
                }
                mxvm::Variable &arg = program->getVariable(arg_var);
                if (arg.type == mxvm::VarType::VAR_INTEGER) {
                    call_c_variadic(&std::snprintf, buffer, sizeof(buffer), spec.c_str(), arg.var_value.int_value);
                } else if (arg.type == mxvm::VarType::VAR_POINTER || arg.type == mxvm::VarType::VAR_EXTERN) {
                    call_c_variadic(&std::snprintf, buffer, sizeof(buffer), spec.c_str(), arg.var_value.ptr_value);
                } else if (arg.type == mxvm::VarType::VAR_FLOAT) {
                    call_c_variadic(&std::snprintf, buffer, sizeof(buffer), spec.c_str(), arg.var_value.float_value);
                } else if (arg.type == mxvm::VarType::VAR_STRING) {
                    call_c_variadic(&std::snprintf, buffer, sizeof(buffer), spec.c_str(), arg.var_value.str_value.c_str());
                } else if (arg.type == mxvm::VarType::VAR_BYTE) {
                    call_c_variadic(&std::snprintf, buffer, sizeof(buffer), spec.c_str(), arg.var_value.int_value);
                } else {
                    call_c_variadic(&std::snprintf, buffer, sizeof(buffer), "%s", "(unsupported)");
                }
                oss << buffer;
            } else {
                oss << spec;
            }
            i = j;
        } else {
            oss << format[i];
        }
    }

    if (dest.type == mxvm::VarType::VAR_POINTER) {
        mxvm::except_assert("snprintf dest pointer is null", dest.var_value.ptr_value != nullptr);
        call_c(&std::strncpy, static_cast<char *>(dest.var_value.ptr_value), oss.str().c_str(), n);
        if (n > 0) {
            reinterpret_cast<char *>(dest.var_value.ptr_value)[n - 1] = '\0';
        }
    } else if (dest.type == mxvm::VarType::VAR_STRING) {
        dest.var_value.str_value = oss.str().substr(0, n);
    } else {
        throw mx::Exception("snprintf destination must be a pointer or string variable.");
    }

    program->vars["%rax"].type = mxvm::VarType::VAR_INTEGER;
    program->vars["%rax"].var_value.type = mxvm::VarType::VAR_INTEGER;
    program->vars["%rax"].var_value.int_value = oss.str().length();
}

static void mxvm_string_strfind(mxvm::Program *program, const mxvm::native::Operands &operand) {
    if (operand.size() != 3)
        throw mx::Exception("strfind requires (haystack, needle, start)");
    if (!program->isVariable(operand[0].op) || !program->isVariable(operand[1].op))
        throw mx::Exception("strfind arguments must be variables");
    mxvm::Variable &hay = program->getVariable(operand[0].op);
    mxvm::Variable &needle = program->getVariable(operand[1].op);

    int64_t start = operand[2].op_value;
    if (program->isVariable(operand[2].op)) {
        mxvm::Variable &iv = program->getVariable(operand[2].op);
        start = iv.var_value.int_value;
    }

    if (!isStringLike(hay) || !isStringLike(needle))
        throw mx::Exception("strfind args must be pointer or string");

    int64_t result = start >= 0 && start <= std::numeric_limits<long>::max()
        ? call_c(&strfind, asReadPtr(hay), asReadPtr(needle), start) : -1;
    program->vars["%rax"].type = mxvm::VarType::VAR_INTEGER;
    program->vars["%rax"].var_value.int_value = result;
}

static void mxvm_string_substr(mxvm::Program *program, const mxvm::native::Operands &operand) {
    if (operand.size() != 5)
        throw mx::Exception("substr requires 5 args");
    if (!program->isVariable(operand[0].op) || !program->isVariable(operand[2].op))
        throw mx::Exception("substr dest/src must be variables");
    mxvm::Variable &dest = program->getVariable(operand[0].op);
    mxvm::Variable &src = program->getVariable(operand[2].op);

    if (!isStringLike(dest) || !isStringLike(src))
        throw mx::Exception("substr dest/src must be pointer or string");

    int64_t size = operand[1].op_value;
    int64_t pos = operand[3].op_value;
    int64_t len = operand[4].op_value;
    if (program->isVariable(operand[1].op))
        size = program->getVariable(operand[1].op).var_value.int_value;
    if (program->isVariable(operand[3].op))
        pos = program->getVariable(operand[3].op).var_value.int_value;
    if (program->isVariable(operand[4].op))
        len = program->getVariable(operand[4].op).var_value.int_value;

    std::string S = asReadPtr(src);
    if (pos < 0)
        pos = 0;
    std::string out = (pos > (int64_t)S.size()) ? "" : S.substr((size_t)pos, (size_t)len);

    if (dest.type == mxvm::VarType::VAR_POINTER) {
        mxvm::except_assert("substr dest ptr null", dest.var_value.ptr_value != nullptr);
        if (size <= 0 || (dest.var_value.buffer_size && (size_t)size > dest.var_value.buffer_size))
            size = (int64_t)dest.var_value.buffer_size;
        call_c(&std::strncpy, static_cast<char *>(dest.var_value.ptr_value), out.c_str(), size);
        if (size > 0)
            reinterpret_cast<char *>(dest.var_value.ptr_value)[size - 1] = '\0';
    } else {
        dest.var_value.str_value = out.substr(0, (size_t)size);
    }

    program->vars["%rax"].type = mxvm::VarType::VAR_INTEGER;
    program->vars["%rax"].var_value.int_value = (int64_t)out.size();
}

static void mxvm_string_strat(mxvm::Program *program, const mxvm::native::Operands &operand) {
    if (operand.size() != 2)
        throw mx::Exception("strat requires a string and a zero-based index.");

    const auto text = getStringFromVar(program, operand[0].op);
    const auto index = program->variableFromOperand(operand[1]);
    if (index.type != mxvm::VarType::VAR_INTEGER)
        throw mx::Exception("strat requires an integer index.");
    const auto offset = index.var_value.int_value;
    if (offset < 0 || static_cast<size_t>(offset) >= text.size())
        throw mx::Exception("strat: index " + std::to_string(offset) + " out of bounds for string of length " +
                            std::to_string(text.size()));

    auto &result = program->vars["%rax"];
    result.type = mxvm::VarType::VAR_INTEGER;
    result.var_value.type = mxvm::VarType::VAR_INTEGER;
    result.var_value.int_value = text.find('\0') == std::string_view::npos
        ? call_c(&strat, text.data(), offset) : static_cast<int64_t>(text[static_cast<size_t>(offset)]);
}

static void mxvm_string_pos(mxvm::Program *program, const mxvm::native::Operands &operand) {
    if (operand.size() != 2)
        throw mx::Exception("pos requires 2 arguments: (substr, s)");

    const auto needle = getStringFromVar(program, operand[0].op);
    const auto text = getStringFromVar(program, operand[1].op);
    int64_t result;
    if (needle.find('\0') == std::string_view::npos && text.find('\0') == std::string_view::npos) {
        result = call_c(&pos, needle.data(), text.data());
    } else {
        const auto position = text.find(needle);
        result = position == std::string_view::npos ? 0 : static_cast<int64_t>(position + 1);
    }

    program->vars["%rax"].var_value.int_value = result;
    program->vars["%rax"].type = mxvm::VarType::VAR_INTEGER;
}

// VM strings can contain embedded NULs. Preserve their byte length when a
// Pascal string operation has to work on the full string.
static void return_string(mxvm::Program &program, char *buffer, size_t length) {
    if (!buffer)
        throw mx::Exception("Could not allocate a string result.");
    mxvm::native::set_pointer_result(program.vars["%rax"], buffer, 1, length + 1, true);
}

static char *copy_bytes(std::string_view text) {
    auto *buffer = static_cast<char *>(call_c(&std::malloc, text.size() + 1));
    if (buffer) {
        call_c(&std::memcpy, buffer, text.data(), text.size());
        buffer[text.size()] = '\0';
    }
    return buffer;
}

static void mxvm_string_copy(mxvm::Program *program, const mxvm::native::Operands &operand) {
    if (operand.size() != 3)
        throw mx::Exception("copy requires 3 arguments: (s, index, count)");

    const auto s = getStringFromVar(program, operand[0].op);
    int64_t index = program->getVariable(operand[1].op).var_value.int_value;
    int64_t count = program->getVariable(operand[2].op).var_value.int_value;

    if (index < 1 || static_cast<size_t>(index - 1) > s.size()) {
        throw mx::Exception("copy: index " + std::to_string(index) + " out of bounds for string of length " + std::to_string(s.size()));
    }
    if (count < 0) {
        throw mx::Exception("copy: count must be non-negative");
    }
    const auto selected = s.substr(static_cast<size_t>(index - 1), static_cast<size_t>(count));
    char *result = s.find('\0') == std::string_view::npos
        ? call_c(&copy, s.data(), index, count) : copy_bytes(selected);
    return_string(*program, result, selected.size());
}

static void mxvm_string_insert(mxvm::Program *program, const mxvm::native::Operands &operand) {
    if (operand.size() != 3)
        throw mx::Exception("insert requires 3 arguments: (source, dest, index)");

    const auto source = getStringFromVar(program, operand[0].op);
    const auto dest = getStringFromVar(program, operand[1].op);
    int64_t index = program->getVariable(operand[2].op).var_value.int_value;

    if (index < 1 || static_cast<size_t>(index - 1) > dest.size())
        throw mx::Exception("insert: index " + std::to_string(index) +
                            " out of bounds for string of length " + std::to_string(dest.size()));
    char *result;
    if (source.find('\0') == std::string_view::npos && dest.find('\0') == std::string_view::npos) {
        result = call_c(&insert, source.data(), dest.data(), index);
    } else {
        std::string text(dest);
        text.insert(static_cast<size_t>(index - 1), source);
        result = copy_bytes(text);
    }
    return_string(*program, result, source.size() + dest.size());
}

static void mxvm_string_delete(mxvm::Program *program, const mxvm::native::Operands &operand) {
    if (operand.size() != 3)
        throw mx::Exception("delete requires 3 arguments: (s, index, count)");

    const auto s = getStringFromVar(program, operand[0].op);
    int64_t index = program->getVariable(operand[1].op).var_value.int_value;
    int64_t count = program->getVariable(operand[2].op).var_value.int_value;

    if (index < 1 || static_cast<size_t>(index - 1) > s.size()) {
        throw mx::Exception("delete: index " + std::to_string(index) + " out of bounds for string of length " + std::to_string(s.size()));
    }
    if (count < 0) {
        throw mx::Exception("delete: count must be non-negative");
    }
    const size_t start = static_cast<size_t>(index - 1);
    const size_t removed = std::min(static_cast<size_t>(count), s.size() - start);
    char *result;
    if (s.find('\0') == std::string_view::npos) {
        result = call_c(&delete_str, s.data(), index, count);
    } else {
        std::string text(s);
        text.erase(start, removed);
        result = copy_bytes(text);
    }
    return_string(*program, result, s.size() - removed);
}

static void mxvm_string_strtoint(mxvm::Program *program, const mxvm::native::Operands &operand) {
    if (operand.size() != 1)
        throw mx::Exception("strtoint requires 1 argument: (string)");

    const auto s = getStringFromVar(program, operand[0].op);
    char *end = nullptr;
    errno = 0;
    const auto result = call_c(&std::strtoll, s.data(), &end, 10);
    auto &reg = program->vars["%rax"];
    mxvm::native::clear_pointer_result(reg);
    reg.type = reg.var_value.type = mxvm::VarType::VAR_INTEGER;
    reg.var_value.int_value = end == s.data() || errno == ERANGE ? 0 : result;
}

// The Windows installer and legacy callers look up this callback by name.
extern "C" void mxvm_string_realtostr(mxvm::Program *program, std::vector<mxvm::Operand> &operands) {
    if (operands.size() != 1)
        throw mx::Exception("realtostr requires 1 argument: (real)");

    using namespace mxvm::native;
    const double value = argument<double, Arguments::typed>(*program, operands.front());
    char *buffer = call_c(&realtostr, value);
    return_string(*program, buffer, buffer ? std::strlen(buffer) : 0);
}

extern "C" mxvm::NativeInvoke mxvm_native_lookup_v1(const char *name) noexcept {
    using namespace mxvm::native;
    static constexpr Export exports[] = {
        bind<&std::strlen>("mxvm_string_strlen"),
        bind<&std::strcmp>("mxvm_string_strcmp"),
        bind<&std::strncpy>("mxvm_string_strncpy"),
        bind<&std::strncat>("mxvm_string_strncat"),
        bind<&inttostr, Arguments::typed, Result::owned_string>("mxvm_string_inttostr"),
        bind<&realtostr, Arguments::typed, Result::owned_string>("mxvm_string_realtostr"),
        bind_adapter<&mxvm_string_snprintf>("mxvm_string_snprintf"),
        bind_adapter<&mxvm_string_strfind>("mxvm_string_strfind"),
        bind_adapter<&mxvm_string_substr>("mxvm_string_substr"),
        bind_adapter<&mxvm_string_strat>("mxvm_string_strat"),
        bind_adapter<&mxvm_string_pos>("mxvm_string_pos"),
        bind_adapter<&mxvm_string_copy>("mxvm_string_copy"),
        bind_adapter<&mxvm_string_insert>("mxvm_string_insert"),
        bind_adapter<&mxvm_string_delete>("mxvm_string_delete"),
        bind_adapter<&mxvm_string_strtoint>("mxvm_string_strtoint"),
    };
    return find_export(name, exports);
}
