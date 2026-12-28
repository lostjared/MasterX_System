#pragma once

#include "mxvm/icode.hpp"

namespace mxvm::native {
    // Pascal format_text lowers to STRING_PRINT buffer, format, values...
    // Insert the declared capacity for the native snprintf call.
    inline std::vector<Operand> string_print_args(Program &program, const Instruction &ins) {
        if (!program.isVariable(ins.op1.op))
            throw mx::Exception("string_print requires a destination buffer");
        const auto &dest = program.getVariable(ins.op1.op);
        if (dest.type != VarType::VAR_STRING || !dest.var_value.buffer_size)
            throw mx::Exception("string_print requires a sized string buffer: " + ins.op1.op);
        // Pascal also passes dynamically constructed formats through integer slots.
        if (!program.isVariable(ins.op2.op))
            throw mx::Exception("string_print requires a format variable");

        Operand capacity;
        capacity.op = std::to_string(dest.var_value.buffer_size);
        std::vector<Operand> args{ins.op1, capacity, ins.op2};
        if (!ins.op3.op.empty())
            args.push_back(ins.op3);
        for (const auto &arg : ins.vop)
            if (!arg.op.empty())
                args.push_back(arg);
        return args;
    }
}
