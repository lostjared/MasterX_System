#include "mxvk.h"

#include <stdlib.h>

#ifdef _WIN32
#include <windows.h>
static HMODULE mxvk_library;
static void *mxvk_symbol(const char *name) {
    return (void *)GetProcAddress(mxvk_library, name);
}
#else
#include <dlfcn.h>
static void *mxvk_library;
static void *mxvk_symbol(const char *name) {
    return dlsym(mxvk_library, name);
}
#endif

static int mxvk_load(void) {
    if (mxvk_library)
        return 1;
    const char *requested = getenv("MXVM_MXVK_LIBRARY");
#ifdef _WIN32
    const char *names[] = {requested, "ls-mxvk.dll", "mxvk.dll", NULL};
    for (size_t i = 0; names[i] && !mxvk_library; ++i)
        mxvk_library = LoadLibraryA(names[i]);
#else
    const char *names[] = {requested, "libls-mxvk.so", "libmxvk.so", "libls-mxvk.dylib", NULL};
    for (size_t i = 0; names[i] && !mxvk_library; ++i)
        mxvk_library = dlopen(names[i], RTLD_NOW | RTLD_LOCAL);
#endif
    return mxvk_library != NULL;
}

#define MXVK_DEFINE(ret, name, args, call_args) \
    ret name args { \
        typedef ret (*function_type) args; \
        static function_type function; \
        if (!function && mxvk_load()) \
            function = (function_type)mxvk_symbol(#name); \
        if (function) \
            return function call_args; \
        return (ret)0; \
    }
MXVK_API_RET(MXVK_DEFINE)
#undef MXVK_DEFINE

#define MXVK_DEFINE(name, args, call_args) \
    void name args { \
        typedef void (*function_type) args; \
        static function_type function; \
        if (!function && mxvk_load()) \
            function = (function_type)mxvk_symbol(#name); \
        if (function) \
            function call_args; \
    }
MXVK_API_VOID(MXVK_DEFINE)
#undef MXVK_DEFINE
