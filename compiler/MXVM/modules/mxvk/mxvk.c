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
#include <limits.h>
#ifdef __linux__
#include <unistd.h>
#elif defined(__APPLE__)
#include <mach-o/dyld.h>
#endif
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
    const char *names[] = {requested, "libls-mxvk.so", "ls-mxvk.so", "libmxvk.so", "libls-mxvk.dylib", NULL};
    for (size_t i = 0; names[i] && !mxvk_library; ++i)
        mxvk_library = dlopen(names[i], RTLD_NOW | RTLD_LOCAL);
    if (!mxvk_library) {
        char executable[PATH_MAX];
        size_t length = 0;
#ifdef __linux__
        const ssize_t read_length = readlink("/proc/self/exe", executable, sizeof(executable) - 1);
        if (read_length > 0) {
            executable[read_length] = '\0';
            length = (size_t)read_length;
        }
#elif defined(__APPLE__)
        uint32_t size = sizeof(executable);
        if (_NSGetExecutablePath(executable, &size) == 0)
            length = strlen(executable);
#endif
        if (length > 0) {
            char *separator = strrchr(executable, '/');
            if (separator)
                *separator = '\0';
            for (int level = 0; level < 6 && !mxvk_library; ++level) {
                char candidate[PATH_MAX];
                const char *suffixes[] = {
                    "/libls-mxvk.so", "/ls-mxvk.so", "/lib/libls-mxvk.so",
                    "/lib/modules/mxvk/libls-mxvk.so", "/modules/ls-mxvk.so",
                    "/libls-mxvk.dylib", "/lib/libls-mxvk.dylib", NULL
                };
                for (size_t i = 0; suffixes[i] && !mxvk_library; ++i) {
                    const size_t base_length = strlen(executable);
                    const size_t suffix_length = strlen(suffixes[i]);
                    if (base_length + suffix_length < sizeof(candidate)) {
                        memcpy(candidate, executable, base_length);
                        memcpy(candidate + base_length, suffixes[i], suffix_length + 1);
                        mxvk_library = dlopen(candidate, RTLD_NOW | RTLD_LOCAL);
                    }
                }
                separator = strrchr(executable, '/');
                if (!separator)
                    break;
                *separator = '\0';
            }
        }
    }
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

