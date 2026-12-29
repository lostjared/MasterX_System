#pragma once

#include "mxvm/icode.hpp"

namespace mxvm {
    // One textual LLVM module for the program and all its MXVM objects.
    std::string generate_llvm(Program &program, Platform platform);
}
