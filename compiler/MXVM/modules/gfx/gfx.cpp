#include "gfx.h"
#include <mxvm/dynamic_library.hpp>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <stdexcept>

namespace {
    namespace fs = std::filesystem;
    namespace library = mxvm::dynamic_library;

#ifdef _WIN32
    constexpr auto filename = "ls-graphics.dll";
#elif defined(__APPLE__)
    constexpr auto filename = "libls-graphics.dylib";
#else
    constexpr auto filename = "libls-graphics.so";
#endif

    // Locate the bridge in a VM install, or the executable when linked statically.
    fs::path location() {
        static int anchor;
#ifdef _WIN32
        HMODULE module = nullptr;
        if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                               GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                               reinterpret_cast<LPCWSTR>(&anchor), &module)) {
            wchar_t path[4096];
            auto size = GetModuleFileNameW(module, path, 4096);
            if (size && size < 4096)
                return fs::path(path).parent_path();
        }
#else
        Dl_info info{};
        if (dladdr(&anchor, &info) && info.dli_fname)
            return fs::absolute(info.dli_fname).parent_path();
#endif
        return {};
    }

    void *load(fs::path path) {
#ifdef _WIN32
        // SDK dependencies such as SDL3.dll can live beside ls-graphics.dll.
        // LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR needs native path separators.
        path.make_preferred();
        if (path.is_absolute())
            return LoadLibraryExW(path.c_str(), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR |
                                  LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
#endif
        return library::open(path.string().c_str());
    }

    void *openRuntime() {
        if (auto requested = std::getenv("MXVM_GFX_LIBRARY"); requested && *requested) {
            if (auto handle = load(requested))
                return handle;
            throw std::runtime_error(std::string("cannot load ") + requested + ": " + library::error());
        }
        const auto dir = location();
        if (!dir.empty()) {
            const auto prefix = dir.filename() == "gfx" ? dir.parent_path().parent_path().parent_path()
                                                       : dir.parent_path();
            for (const auto &base : {dir, prefix / "bin", prefix / "lib", prefix / "modules",
                                     prefix / "share/applications/MasterX/modules"}) {
                if (auto handle = load(base / filename))
                    return handle;
            }
        }
#ifdef __APPLE__
        if (auto handle = load("@rpath/libls-graphics.dylib"))
            return handle;
#endif
#ifdef GFX_CONFIGURED_LIBRARY
        if (auto handle = load(GFX_CONFIGURED_LIBRARY))
            return handle;
#endif
        if (auto handle = load(filename))
            return handle;
        throw std::runtime_error(std::string("cannot load ") + filename + ": " + library::error() +
                                 ". Set MXVM_GFX_LIBRARY to the installed library path");
    }

    struct Runtime {
        std::unique_ptr<void, decltype(&library::close)> handle{openRuntime(), &library::close};
#define GFX_API(result, name, params, args, slot) decltype(&::name) name = nullptr;
#include "api.def"
#undef GFX_API

        Runtime() {
            // Validate the complete API before opening a window.
#define GFX_API(result, name, params, args, slot) \
            name = reinterpret_cast<decltype(name)>(library::symbol(handle.get(), #name)); \
            if (!name || name == &::name) throw std::runtime_error("invalid ls-graphics symbol " #name);
#include "api.def"
#undef GFX_API
        }
        ~Runtime() { gfx_close(); }
    };

    std::unique_ptr<Runtime> runtime;
    bool failed = false;

    template<class Result, class Call>
    Result dispatch(Call call) noexcept {
        try {
            if (!runtime && !failed)
                runtime = std::make_unique<Runtime>();
            if (runtime)
                return call(*runtime);
        } catch (const std::exception &error) {
            std::fprintf(stderr, "MXVM gfx: %s\n", error.what());
            failed = true;
        } catch (...) {
            std::fputs("MXVM gfx: graphics runtime failure\n", stderr);
            failed = true;
        }
        return Result();
    }
}

#define GFX_API(result, name, params, args, slot) \
    result name params { \
        return dispatch<result>([&](Runtime &api) { return api.name args; }); \
    }
#include "api.def"
#undef GFX_API

// Release SDL resources and the SDK library before the VM unloads this DLL.
void gfx_shutdown() noexcept {
    runtime.reset();
    failed = false;
}
