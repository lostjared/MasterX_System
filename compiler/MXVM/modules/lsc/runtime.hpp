#pragma once
#include <cstdint>

extern "C" {
#define LSC_API(result, name, args, slot) result name args;
#include "api.def"
#undef LSC_API
}
