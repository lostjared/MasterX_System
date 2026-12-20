#ifndef MXVM_MXVK_H
#define MXVM_MXVK_H

#ifdef __cplusplus
extern "C" {
#endif

#include "mxvk_api.h"

#define MXVK_DECLARE(ret, name, args, call_args) ret name args;
MXVK_API_RET(MXVK_DECLARE)
#undef MXVK_DECLARE
#define MXVK_DECLARE(name, args, call_args) void name args;
MXVK_API_VOID(MXVK_DECLARE)
#undef MXVK_DECLARE

#ifdef __cplusplus
}
#endif

#endif
