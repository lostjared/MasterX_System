#ifndef MXVM_NATIVE_CALL_HPP
#define MXVM_NATIVE_CALL_HPP

#include <mxvm/icode.hpp>
#include <array>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <string_view>
#include <type_traits>

#ifndef __EMSCRIPTEN__
#include <ffi.h>
#endif

namespace mxvm::native {

#ifndef __EMSCRIPTEN__
template <class T>
ffi_type *ffi_type_of() {
    if constexpr (std::is_void_v<T>)
        return &ffi_type_void;
    else if constexpr (std::is_pointer_v<T>)
        return &ffi_type_pointer;
    else if constexpr (std::is_same_v<T, float>)
        return &ffi_type_float;
    else if constexpr (std::is_same_v<T, double>)
        return &ffi_type_double;
    else if constexpr (std::is_integral_v<T> && sizeof(T) == 4)
        return std::is_signed_v<T> ? &ffi_type_sint32 : &ffi_type_uint32;
    else {
        static_assert(std::is_integral_v<T> && sizeof(T) == 8, "Unsupported module ABI type");
        return std::is_signed_v<T> ? &ffi_type_sint64 : &ffi_type_uint64;
    }
}

template <class R, class... Args>
struct CallInterface {
    std::array<ffi_type *, sizeof...(Args)> types{ffi_type_of<Args>()...};
    ffi_cif cif{};

    explicit CallInterface(unsigned fixed = 0) {
        const auto status = fixed
            ? ffi_prep_cif_var(&cif, FFI_DEFAULT_ABI, fixed, sizeof...(Args), ffi_type_of<R>(), types.data())
            : ffi_prep_cif(&cif, FFI_DEFAULT_ABI, sizeof...(Args), ffi_type_of<R>(), types.data());
        if (status != FFI_OK)
            throw mx::Exception("Could not prepare the native module call signature.");
    }
};

template <class R>
R call_prepared(ffi_cif &cif, void (*function)(), void **values) {
    if constexpr (std::is_void_v<R>) {
        ffi_call(&cif, function, nullptr, values);
    } else {
        // libffi widens integral returns smaller than a machine register.
        using Register = std::conditional_t<std::is_signed_v<R>, ffi_sarg, ffi_arg>;
        using Storage = std::conditional_t<std::is_integral_v<R> && sizeof(R) < sizeof(ffi_arg), Register, R>;
        Storage result{};
        ffi_call(&cif, function, &result, values);
        return static_cast<R>(result);
    }
}
#endif

// Deduce the ABI from the C declaration. Conversions at the call site are
// applied before libffi sees the argument storage.
template <class R, class... Args>
R call_c(R (*function)(Args...), std::type_identity_t<Args>... args) {
#ifdef __EMSCRIPTEN__
    return function(args...);
#else
    static CallInterface<R, Args...> signature;
    std::array<void *, sizeof...(Args)> values{&args...};
    return call_prepared<R>(signature.cif, FFI_FN(function), values.data());
#endif
}

template <class R, class... Fixed, class... Args>
R call_c_variadic(R (*function)(Fixed..., ...), Args... args) {
#ifdef __EMSCRIPTEN__
    return function(args...);
#else
    static_assert(sizeof...(Fixed) > 0 && sizeof...(Args) >= sizeof...(Fixed));
    static CallInterface<R, Args...> signature(sizeof...(Fixed));
    std::array<void *, sizeof...(Args)> values{&args...};
    return call_prepared<R>(signature.cif, FFI_FN(function), values.data());
#endif
}

enum class Arguments { typed, sdl, mxvk };
enum class Result { automatic, pointer_handle, boolean, owned_string };

class Operands {
  public:
    explicit Operands(const Instruction &instruction)
        : instruction(instruction), count(!instruction.op2.op.empty() +
              !instruction.op3.op.empty() + instruction.vop.size()) {
        if ((instruction.op2.op.empty() && count != 0) ||
            (instruction.op3.op.empty() && count > 1))
            throw mx::Exception(instruction.op1.op + ": malformed native arguments");
    }

    size_t size() const { return count; }
    bool empty() const { return count == 0; }

    const Operand &operator[](size_t index) const {
        if (index == 0)
            return instruction.op2;
        if (index == 1)
            return instruction.op3;
        return instruction.vop[index - 2];
    }

  private:
    const Instruction &instruction;
    size_t count;
};

template <class T, Arguments policy>
T argument(Program &program, const Operand &operand) {
    const auto *variable = operand.type == OperandType::OP_VARIABLE
        ? program.findVariable(operand.op) : nullptr;
    if constexpr (std::is_same_v<T, const char *>) {
        if (variable && variable->type == VarType::VAR_STRING)
            return variable->var_value.str_value.c_str();
        if (variable && variable->type == VarType::VAR_POINTER && variable->var_value.ptr_value)
            return static_cast<const char *>(variable->var_value.ptr_value);
        if constexpr (policy == Arguments::sdl)
            return variable ? "" : operand.op.c_str();
    } else if constexpr (std::is_pointer_v<T>) {
        if (variable && (variable->type == VarType::VAR_POINTER || variable->type == VarType::VAR_EXTERN)
            && variable->var_value.ptr_value)
            return static_cast<T>(variable->var_value.ptr_value);
    } else {
        if (variable) {
            const auto &value = variable->var_value;
            if (variable->type == VarType::VAR_INTEGER || variable->type == VarType::VAR_BYTE)
                return static_cast<T>(value.int_value);
            if (variable->type == VarType::VAR_FLOAT) {
                if constexpr (std::is_integral_v<T>) {
                    const long double limit = static_cast<long double>(std::numeric_limits<T>::max() / 2 + 1) * 2;
                    const long double number = value.float_value;
                    if (!(number >= std::numeric_limits<T>::lowest() && number < limit))
                        throw mx::Exception("Native argument is out of range: " + operand.op);
                }
                return static_cast<T>(value.float_value);
            }
            if constexpr (policy == Arguments::sdl && std::is_integral_v<T>) {
                if (variable->type == VarType::VAR_POINTER)
                    return static_cast<T>(reinterpret_cast<uintptr_t>(value.ptr_value));
            }
        } else if constexpr (policy == Arguments::mxvk) {
            if constexpr (std::is_floating_point_v<T>)
                return static_cast<T>(std::stod(operand.op));
            else
                return static_cast<T>(std::stoll(operand.op, nullptr, 0));
        } else if (operand.type == OperandType::OP_CONSTANT) {
            return static_cast<T>(operand.op_value);
        }
    }
    throw mx::Exception("Invalid native argument: " + operand.op);
}

inline void set_pointer_result(Variable &reg, const void *pointer, size_t element_size = 0,
                               size_t count = 0, bool owned = false) {
    if (reg.type == VarType::VAR_POINTER && reg.var_value.owns && reg.var_value.ptr_value != pointer)
        std::free(reg.var_value.ptr_value);
    reg.type = reg.var_value.type = VarType::VAR_POINTER;
    reg.var_value.ptr_value = const_cast<void *>(pointer);
    reg.var_value.ptr_size = element_size;
    reg.var_value.ptr_count = count;
    reg.var_value.owns = owned;
    reg.var_value.released = false;
}

inline void clear_pointer_result(Variable &reg) {
    if (reg.type == VarType::VAR_POINTER && reg.var_value.owns)
        set_pointer_result(reg, nullptr);
}

template <auto Function, Arguments policy, Result result_policy, class R, class... Args>
void invoke(Program &program, const Instruction &instruction, Variable &reg, R (*)(Args...)) {
    const Operands operands(instruction);
    if (operands.size() != sizeof...(Args))
        throw mx::Exception(instruction.op1.op + ": expected " + std::to_string(sizeof...(Args)) + " arguments");

    // Read directly from the instruction. The parser packs the first two
    // operands inline and stores the remainder in vop.
    auto call = [&]<size_t... Index>(std::index_sequence<Index...>) {
        return call_c(Function, argument<Args, policy>(program, operands[Index])...);
    };
    if constexpr (std::is_void_v<R>) {
        call(std::index_sequence_for<Args...>{});
    } else {
        const R result = call(std::index_sequence_for<Args...>{});
        if constexpr (std::is_pointer_v<R>) {
            if constexpr (result_policy == Result::owned_string) {
                if (!result)
                    throw mx::Exception(instruction.op1.op + ": could not allocate the string result.");
                set_pointer_result(reg, result, 1, std::strlen(result) + 1, true);
            } else {
                set_pointer_result(reg, result);
            }
        } else if constexpr (result_policy == Result::pointer_handle) {
            set_pointer_result(reg, reinterpret_cast<void *>(static_cast<uintptr_t>(result)));
        } else {
            clear_pointer_result(reg);
            if constexpr (std::is_floating_point_v<R>) {
                reg.type = reg.var_value.type = VarType::VAR_FLOAT;
                reg.var_value.float_value = result;
            } else {
                reg.type = reg.var_value.type = VarType::VAR_INTEGER;
                reg.var_value.int_value = result_policy == Result::boolean ? result != 0 : static_cast<int64_t>(result);
            }
        }
    }
}

struct Export {
    const char *name;
    NativeInvoke invoke;
};

template <auto Function, Arguments policy = Arguments::typed, Result result_policy = Result::automatic>
constexpr Export bind(const char *name) {
    return {name, [](Program &program, const Instruction &instruction, Variable &reg) {
        invoke<Function, policy, result_policy>(program, instruction, reg, Function);
    }};
}

template <void (*Adapter)(Program *, const Operands &)>
constexpr Export bind_adapter(const char *name) {
    return {name, [](Program &program, const Instruction &instruction, Variable &) {
        Adapter(&program, Operands(instruction));
    }};
}

template <size_t N>
NativeInvoke find_export(std::string_view name, const Export (&exports)[N]) noexcept {
    for (const auto &entry : exports)
        if (entry.name == name)
            return entry.invoke;
    return nullptr;
}
} // namespace mxvm::native

#endif
