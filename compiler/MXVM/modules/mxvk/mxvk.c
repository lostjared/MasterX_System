#include "mxvk.h"

#include <stdio.h>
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
    // The packaged MXVK DLL and its media dependencies live together in
    // modules/, while the VM and native games run from bin/.
    return LoadLibraryExA(path, NULL, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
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
static void *mxvk_load_path(const char *base, const char *suffix) {
    char path[PATH_MAX];
    const int length = snprintf(path, sizeof(path), "%s%s", base, suffix);
    if (length < 0 || (size_t)length >= sizeof(path))
        return NULL;
    return dlopen(path, RTLD_NOW | RTLD_LOCAL);
}

static void *mxvk_symbol(const char *name) {
    return dlsym(mxvk_library, name);
}
#endif

#ifdef __APPLE__
/* Metal drawables are autoreleased. A command-line VM has no AppKit event
   loop to drain a pool between frames, so drain one after presentation. */
static void *mxvk_frame_pool_push(void) {
    typedef void *(*push_fn)(void);
    push_fn push = (push_fn)dlsym(RTLD_DEFAULT, "objc_autoreleasePoolPush");
    return push ? push() : NULL;
}

static void mxvk_frame_pool_pop(void *pool) {
    typedef void (*pop_fn)(void *);
    pop_fn pop = (pop_fn)dlsym(RTLD_DEFAULT, "objc_autoreleasePoolPop");
    if (pool && pop)
        pop(pool);
}
#endif

static int mxvk_load(void) {
    if (mxvk_library)
        return 1;
    const char *requested = getenv("MXVM_MXVK_LIBRARY");
#ifdef _WIN32
    if (requested && *requested) {
        mxvk_library = LoadLibraryA(requested);
        if (!mxvk_library)
            fprintf(stderr, "MXVM MXVK: could not load '%s' (Windows error %lu)\n",
                    requested, (unsigned long)GetLastError());
        return mxvk_library != NULL;
    }
    const char *names[] = {"ls-mxvk.dll", "mxvk.dll", NULL};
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
    if (requested && *requested) {
        mxvk_library = dlopen(requested, RTLD_NOW | RTLD_LOCAL);
        if (!mxvk_library)
            fprintf(stderr, "MXVM MXVK: could not load '%s': %s\n", requested, dlerror());
        return mxvk_library != NULL;
    }
#ifdef __APPLE__
    /* The compiler records the selected runtime directory as an rpath. */
    mxvk_library = dlopen("@rpath/libls-mxvk.dylib", RTLD_NOW | RTLD_LOCAL);
#endif
    const char *names[] = {"libls-mxvk.so", "ls-mxvk.so", "libmxvk.so", "libls-mxvk.dylib", NULL};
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
                const char *suffixes[] = {
                    "/libls-mxvk.so", "/ls-mxvk.so", "/lib/libls-mxvk.so",
                    "/lib/modules/mxvk/libls-mxvk.so", "/modules/ls-mxvk.so",
                    "/modules/libls-mxvk.so",
                    "/share/applications/MasterX/modules/libls-mxvk.so",
                    "/libls-mxvk.dylib", "/lib/libls-mxvk.dylib",
#ifdef __APPLE__
                    "/Resources/mxvm/lib/libls-mxvk.dylib",
                    "/Resources/mxvm/lib/modules/mxvk/libls-mxvk.dylib",
#endif
                    NULL
                };
                for (size_t i = 0; suffixes[i] && !mxvk_library; ++i)
                    mxvk_library = mxvk_load_path(executable, suffixes[i]);
                separator = strrchr(executable, '/');
                if (!separator)
                    break;
                *separator = '\0';
            }
        }
    }
#ifdef MXVK_CONFIGURED_LIBRARY
    if (!mxvk_library)
        mxvk_library = dlopen(MXVK_CONFIGURED_LIBRARY, RTLD_NOW | RTLD_LOCAL);
#endif
#ifdef __APPLE__
    if (!mxvk_library) {
        const char *home = getenv("HOME");
        const char *suffix = "/Applications/MasterX.app/Contents/Resources/mxvm/lib/libls-mxvk.dylib";
        if (home && home[0] == '/')
            mxvk_library = mxvk_load_path(home, suffix);
        if (!mxvk_library)
            mxvk_library = dlopen("/Applications/MasterX.app/Contents/Resources/mxvm/lib/libls-mxvk.dylib",
                                  RTLD_NOW | RTLD_LOCAL);
    }
#endif
#ifdef __linux__
    if (!mxvk_library) {
        const char *data_home = getenv("XDG_DATA_HOME");
        const char *home = getenv("HOME");
        if (data_home && data_home[0] == '/')
            mxvk_library = mxvk_load_path(data_home, "/applications/MasterX/modules/libls-mxvk.so");
        else if (home && home[0] == '/')
            mxvk_library = mxvk_load_path(home, "/.local/share/applications/MasterX/modules/libls-mxvk.so");
    }
#endif
#endif
    if (!mxvk_library) {
        static int reported;
        if (!reported) {
            fprintf(stderr, "MXVM MXVK: could not load the MXVK runtime. "
                            "Set MXVM_MXVK_LIBRARY to the full library path.\n");
            reported = 1;
        }
    }
    return mxvk_library != NULL;
}

#define MXVK_DEFINE(ret, name, args, call_args) \
    ret name args { \
        typedef ret (*function_type) args; \
        static function_type function; \
        if (!function && mxvk_load()) { \
            function = (function_type)mxvk_symbol(#name); \
            if (!function) fprintf(stderr, "MXVM MXVK: missing runtime symbol %s\n", #name); \
        } \
        if (function) { \
            MXVK_CALL_WITH_FRAME_POOL(ret, name, function, call_args) \
        } \
        return (ret)0; \
    }
#ifdef __APPLE__
#define MXVK_CALL_WITH_FRAME_POOL(ret, name, function, call_args) \
    void *pool = strcmp(#name, "mxvk_present") == 0 ? mxvk_frame_pool_push() : NULL; \
    ret result = function call_args; \
    if (pool) mxvk_frame_pool_pop(pool); \
    return result;
#else
#define MXVK_CALL_WITH_FRAME_POOL(ret, name, function, call_args) \
    return function call_args;
#endif
MXVK_API_RET(MXVK_DEFINE)
#undef MXVK_DEFINE
#undef MXVK_CALL_WITH_FRAME_POOL

#define MXVK_DEFINE(name, args, call_args) \
    void name args { \
        typedef void (*function_type) args; \
        static function_type function; \
        if (!function && mxvk_load()) { \
            function = (function_type)mxvk_symbol(#name); \
            if (!function) fprintf(stderr, "MXVM MXVK: missing runtime symbol %s\n", #name); \
        } \
        if (function) \
            function call_args; \
    }
MXVK_API_VOID(MXVK_DEFINE)
#undef MXVK_DEFINE

char *mxvk_console_line(void) {
    static char line[256];
    size_t length = 0;
    int ch;
    while ((ch = mxvk_console_read()) > 0) {
        if (length + 1 < sizeof(line))
            line[length++] = (char)ch;
    }
    line[ch == 0 ? length : 0] = '\0';
    return line;
}

int mxvk_console_text_equal(const char *left, const char *right) {
    return left && right && strcmp(left, right) == 0;
}

