#include "mxvk.h"

#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
static HMODULE mxvk_library;
static HMODULE mxvk_load_path(const char *base, const char *suffix) {
    char path[MAX_PATH];
    const size_t base_length = strlen(base);
    const size_t suffix_length = strlen(suffix);
    if (base_length + suffix_length >= MAX_PATH)
        return NULL;
    memcpy(path, base, base_length);
    memcpy(path + base_length, suffix, suffix_length + 1);
    return LoadLibraryA(path);
}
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
    if (!mxvk_library) {
        char executable[MAX_PATH];
        DWORD length = GetModuleFileNameA(NULL, executable, MAX_PATH);
        if (length > 0 && length < MAX_PATH) {
            char *separator = strrchr(executable, '\\');
            if (separator)
                *separator = '\0';
            for (int level = 0; level < 5 && !mxvk_library; ++level) {
                mxvk_library = mxvk_load_path(executable, "\\ls-mxvk.dll");
                if (!mxvk_library) {
                    mxvk_library = mxvk_load_path(executable, "\\bin\\ls-mxvk.dll");
                }
                if (!mxvk_library) {
                    mxvk_library = mxvk_load_path(executable, "\\modules\\ls-mxvk.dll");
                }
                separator = strrchr(executable, '\\');
                if (!separator)
                    break;
                *separator = '\0';
            }
        }
    }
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

