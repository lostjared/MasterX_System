#include "gfx.h"
#include "../sdk_library.hpp"

#ifndef GFX_CONFIGURED_LIBRARY
#define GFX_CONFIGURED_LIBRARY nullptr
#endif

namespace {
    namespace library = mxvm::dynamic_library;
    struct Runtime {
        static constexpr auto module = "gfx";
        std::unique_ptr<void, decltype(&library::close)> handle{
            mxvm::sdk::openRuntime(module, "ls-graphics", "MXVM_GFX_LIBRARY", GFX_CONFIGURED_LIBRARY), &library::close};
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

    mxvm::sdk::Bridge<Runtime> bridge;
}

#define GFX_API(result, name, params, args, slot) \
    result name params { \
        return bridge.dispatch<result>([&](Runtime &api) { return api.name args; }); \
    }
#include "api.def"
#undef GFX_API

// Release SDL resources and the SDK library before the VM unloads this DLL.
void gfx_shutdown() noexcept {
    bridge.shutdown();
}
