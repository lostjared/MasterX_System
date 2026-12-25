#pragma once

#include "mxvm/icode.hpp"

namespace mxvm::native {

struct ReturnMoves {
    std::vector<bool> publish, capture;
};

// The Pascal frontend publishes pointer results in arg0. The caller may
// restore saved slots between CALL and the move that consumes the result.
template <typename LocalCall>
ReturnMoves pointer_return_moves(const std::vector<Instruction> &code, const std::string &unit,
                                 LocalCall local_call) {
    ReturnMoves result{std::vector<bool>(code.size()), std::vector<bool>(code.size())};
    const auto local_name = [&](std::string_view name) {
        if (name.starts_with(unit) && name.size() > unit.size() && name[unit.size()] == '.')
            name.remove_prefix(unit.size() + 1);
        return name;
    };
    for (size_t pc = 0; pc < code.size(); ++pc) {
        const auto &ins = code[pc];
        if (ins.instruction != MOV) continue;
        const auto dest = local_name(ins.op1.op), source = local_name(ins.op2.op);
        if (dest == "arg0") {
            size_t next = pc + 1;
            while (next < code.size() &&
                   (code[next].instruction == FREE || code[next].instruction == POP)) ++next;
            result.publish[pc] = next < code.size() && code[next].instruction == RET;
        }
        if (source == "arg0" && dest.starts_with("_tmpptr")) {
            size_t call = pc;
            while (call && code[call - 1].instruction == POP) --call;
            result.capture[pc] = call && code[call - 1].instruction == CALL &&
                local_call(code[call - 1].op1.op);
        }
    }
    return result;
}

} // namespace mxvm::native
