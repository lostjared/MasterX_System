#include "cstd.h"
#include "../sdk_library.hpp"

#ifndef CSTD_CONFIGURED_LIBRARY
#define CSTD_CONFIGURED_LIBRARY nullptr
#endif

namespace {
    namespace library = mxvm::dynamic_library;
    struct Runtime {
        static constexpr auto module = "cstd";
        std::unique_ptr<void, decltype(&library::close)> handle{
            mxvm::sdk::openRuntime(module, "cstd", "MXVM_CSTD_LIBRARY", CSTD_CONFIGURED_LIBRARY), &library::close};
#define CSTD_API(result, name, params, args, slot) decltype(&::name) name = nullptr;
#include "api.def"
#undef CSTD_API
        using DirPath = int (*)(unsigned long long, int, char *, int);
        DirPath dirPath = reinterpret_cast<DirPath>(library::symbol(handle.get(), "cstd_dir_path"));
        std::string path;

        Runtime() {
            if (!dirPath)
                throw std::runtime_error("invalid cstd symbol cstd_dir_path");
#define CSTD_API(result, name, params, args, slot) \
            name = reinterpret_cast<decltype(name)>(library::symbol(handle.get(), #name)); \
            if (!name || name == &::name) throw std::runtime_error("invalid cstd symbol " #name);
#include "api.def"
#undef CSTD_API
        }
    };

    mxvm::sdk::Bridge<Runtime> bridge;
}

#define CSTD_API(result, name, params, args, slot) \
    result name params { \
        return bridge.dispatch<result>([&](Runtime &api) { return api.name args; }); \
    }
#include "api.def"
#undef CSTD_API

int cstd_ready() {
    return bridge.dispatch<int>([](Runtime &) { return 1; });
}

// Only the bridge supplies writable host memory to the SDK. The frontend
// copies this borrowed result into checked ls-C storage before the next call.
const char *cstd_dir_path_text(unsigned long long handle, int entry) {
    return bridge.dispatch<const char *>([&](Runtime &api) -> const char * {
        int length = api.dirPath(handle, entry, nullptr, 0);
        if (length < 0 || length >= 1024 * 1024)
            return nullptr;
        api.path.resize(length + 1);
        if (api.dirPath(handle, entry, api.path.data(), length + 1) != length)
            return nullptr;
        return api.path.c_str();
    });
}

// Release the SDK library before the VM unloads this DLL.
void cstd_shutdown() noexcept {
    bridge.shutdown();
}
