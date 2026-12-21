#include "mxvk.h"
#include <mxvm/icode.hpp>
#include <type_traits>
#include <utility>

namespace {
using mxvm::Operand;
using mxvm::Program;
using mxvm::VarType;

template <typename T>
T argument(Program &program, const Operand &operand) {
    if (program.isVariable(operand.op)) {
        const auto &variable = program.getVariable(operand.op);
        const auto &value = variable.var_value;
        if constexpr (std::is_same_v<T, const char *>) {
            if (variable.type == VarType::VAR_STRING)
                return value.str_value.c_str();
            if (variable.type == VarType::VAR_POINTER && value.ptr_value)
                return static_cast<const char *>(value.ptr_value);
        } else {
            if (variable.type == VarType::VAR_FLOAT)
                return static_cast<T>(value.float_value);
            if (variable.type == VarType::VAR_INTEGER || variable.type == VarType::VAR_BYTE)
                return static_cast<T>(value.int_value);
        }
    } else if constexpr (std::is_floating_point_v<T>) {
        return static_cast<T>(std::stod(operand.op));
    } else if constexpr (std::is_integral_v<T>) {
        return static_cast<T>(std::stoll(operand.op, nullptr, 0));
    }
    throw mx::Exception("Invalid MXVK argument: " + operand.op);
}

template <typename R, typename... A, size_t... I>
void invoke(Program &program, const std::vector<Operand> &operands,
            R (*function)(A...), std::index_sequence<I...>) {
    if constexpr (std::is_void_v<R>) {
        function(argument<A>(program, operands[I])...);
    } else {
        const auto result = function(argument<A>(program, operands[I])...);
        auto &reg = program.vars["%rax"];
        if constexpr (std::is_same_v<R, char *>) {
            reg.type = reg.var_value.type = VarType::VAR_POINTER;
            reg.var_value.ptr_value = result;
            reg.var_value.ptr_size = 0;
            reg.var_value.ptr_count = 0;
            reg.var_value.owns = false;
        } else if constexpr (std::is_floating_point_v<R>) {
            reg.type = reg.var_value.type = VarType::VAR_FLOAT;
            reg.var_value.float_value = result;
        } else {
            reg.type = reg.var_value.type = VarType::VAR_INTEGER;
            reg.var_value.int_value = static_cast<int64_t>(result);
        }
    }
}

template <typename R, typename... A>
void invoke(Program &program, const std::vector<Operand> &operands,
            R (*function)(A...), const char *name) {
    if (operands.size() != sizeof...(A))
        throw mx::Exception(std::string(name) + ": expected " +
                            std::to_string(sizeof...(A)) + " arguments");
    invoke(program, operands, function, std::index_sequence_for<A...>{});
}
}

#define MXVK_WRAP(name) \
    extern "C" void mxvm_mxvk_##name(Program *program, std::vector<Operand> &operands) { \
        invoke(*program, operands, &name, #name); \
    }
MXVK_VM_FUNCTIONS(MXVK_WRAP)
#undef MXVK_WRAP
