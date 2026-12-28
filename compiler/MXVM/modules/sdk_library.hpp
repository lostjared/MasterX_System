#pragma once

#include <mxvm/dynamic_library.hpp>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <string>

namespace mxvm::sdk {
    namespace fs = std::filesystem;
    namespace library = mxvm::dynamic_library;

    // Locate the bridge in a VM install, or the executable when linked statically.
    inline fs::path location() {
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

    inline void *load(fs::path path) {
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

    inline void *openRuntime(const char *module, const char *baseName, const char *variable,
                             const char *configured) {
#ifdef _WIN32
        const std::string filename = std::string(baseName) + ".dll";
#elif defined(__APPLE__)
        const std::string filename = "lib" + std::string(baseName) + ".dylib";
#else
        const std::string filename = "lib" + std::string(baseName) + ".so";
#endif
        if (auto requested = std::getenv(variable); requested && *requested) {
            if (auto handle = load(requested))
                return handle;
            throw std::runtime_error(std::string("cannot load ") + requested + ": " + library::error());
        }
        const auto dir = location();
        if (!dir.empty()) {
            const auto prefix = dir.filename() == module ? dir.parent_path().parent_path().parent_path()
                                                       : dir.parent_path();
            for (const auto &base : {dir, prefix / "bin", prefix / "lib", prefix / "modules",
                                     prefix / "share/applications/MasterX/modules"}) {
                if (auto handle = load(base / filename))
                    return handle;
            }
        }
#ifdef __APPLE__
        if (auto handle = load("@rpath/" + filename))
            return handle;
#endif
        if (configured) {
            if (auto handle = load(configured))
                return handle;
        }
        if (auto handle = load(filename))
            return handle;
        throw std::runtime_error(std::string("cannot load ") + filename + ": " + library::error() +
                                 ". Set " + variable + " to the installed library path");
    }

    template<class Runtime>
    class Bridge {
        std::unique_ptr<Runtime> runtime;
        bool failed = false;
      public:
        void shutdown() noexcept {
            runtime.reset();
            failed = false;
        }

        template<class Result, class Call>
        Result dispatch(Call call) noexcept {
            try {
                if (!runtime && !failed)
                    runtime = std::make_unique<Runtime>();
                if (runtime)
                    return call(*runtime);
            } catch (const std::exception &error) {
                std::fprintf(stderr, "MXVM %s: %s\n", Runtime::module, error.what());
                failed = true;
            } catch (...) {
                std::fprintf(stderr, "MXVM %s: runtime failure\n", Runtime::module);
                failed = true;
            }
            return Result();
        }
    };
} // namespace mxvm::sdk
