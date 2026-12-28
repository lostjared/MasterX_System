#pragma once

#ifdef __cplusplus
extern "C" {
#endif

#define CSTD_API(result, name, params, args, slot) result name params;
#include "api.def"
#undef CSTD_API
int cstd_ready(void);
const char *cstd_dir_path_text(unsigned long long handle, int entry);

#ifdef __cplusplus
}
#endif
