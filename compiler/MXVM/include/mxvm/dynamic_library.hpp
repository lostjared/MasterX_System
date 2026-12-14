#ifndef MXVM_DYNAMIC_LIBRARY_HPP
#define MXVM_DYNAMIC_LIBRARY_HPP

#include <string>

#ifdef _MSC_VER
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <system_error>
#else
#include <dlfcn.h>
#endif

namespace mxvm::dynamic_library {

#ifdef _MSC_VER
    inline void *open(const char *path) {
        if (path != nullptr)
            return LoadLibraryA(path);
        HMODULE executable = nullptr;
        return GetModuleHandleExW(0, nullptr, &executable) ? executable : nullptr;
    }

    inline void *symbol(void *handle, const char *name) {
        return reinterpret_cast<void *>(GetProcAddress(static_cast<HMODULE>(handle), name));
    }

    inline bool close(void *handle) {
        return FreeLibrary(static_cast<HMODULE>(handle)) != FALSE;
    }

    inline std::string error() {
        return std::system_category().message(static_cast<int>(GetLastError()));
    }
#else
    inline void *open(const char *path) {
        return dlopen(path, RTLD_LAZY);
    }

    inline void *symbol(void *handle, const char *name) {
        return dlsym(handle, name);
    }

    inline bool close(void *handle) {
        return dlclose(handle) == 0;
    }

    inline std::string error() {
        const char *message = dlerror();
        return message ? message : "";
    }
#endif

}  // namespace mxvm::dynamic_library

#endif
