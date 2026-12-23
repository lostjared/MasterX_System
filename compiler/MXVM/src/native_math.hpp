#pragma once

#include <string>
#include <unordered_set>

namespace mxvm::native {

inline const std::unordered_set<std::string> c_math_functions = {
    "fabs", "sqrt", "pow", "sin", "cos", "tan", "floor", "ceil",
    "exp", "exp2", "log", "log10", "log2", "fmod", "atan2", "asin",
    "acos", "atan", "sinh", "cosh", "tanh", "hypot", "round", "trunc"
};

}
