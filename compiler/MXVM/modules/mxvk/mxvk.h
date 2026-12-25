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

/* Read one queued command. The returned text is valid until the next call. */
/* Borrowed static buffer; callers must not free it. Overwritten on the next call. */
char *mxvk_console_line(void);
int mxvk_console_text_equal(const char *left, const char *right);

#ifdef __cplusplus
}
#endif

#endif
