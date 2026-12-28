#pragma once

#ifdef __cplusplus
extern "C" {
#endif

#define GFX_API(result, name, params, args, slot) result name params;
#include "api.def"
#undef GFX_API

#ifdef __cplusplus
}
#endif
