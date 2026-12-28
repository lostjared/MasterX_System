#pragma once

#include "mxvm/icode.hpp"

namespace mxvm::native {
    // Approximate hot regions from in-frame back edges. The difference array
    // keeps even deeply nested loops linear in the number of instructions.
    // These weights only influence ranking, never liveness or eligibility.
    inline std::vector<unsigned> register_weights(const Program &program, size_t first, size_t end) {
        std::vector<int> depth(end - first + 1);
        for (size_t pc = first; pc < end; ++pc) {
            const auto &ins = program.inc[pc];
            const auto op = ins.instruction;
            if (!((op >= JMP && op <= JB) || (op >= JAE && op <= JNS)))
                continue;
            const auto target = program.labels.find(ins.op1.op);
            if (target == program.labels.end() || target->second.second)
                continue;
            const auto start = target->second.first;
            if (start >= first && start < pc) {
                ++depth[start - first];
                --depth[pc + 1 - first];
            }
        }
        int active = 0;
        std::vector<unsigned> weights(end - first);
        for (size_t i = 0; i < weights.size(); ++i) {
            active += depth[i];
            // Cap the bonus since several branches may share one loop header.
            weights[i] = active == 0 ? 1 : active == 1 ? 8 : 32;
        }
        return weights;
    }
}
