#include "gfx.h"
#include "../native_call.hpp"

void gfx_shutdown() noexcept;

extern "C" void mxvm_native_shutdown_v1() noexcept {
    gfx_shutdown();
}

extern "C" mxvm::NativeInvoke mxvm_native_lookup_v1(const char *name) noexcept {
    using namespace mxvm::native;
    static constexpr Export exports[] = {
#define GFX_API(result, function, params, args, slot) bind<&function, Arguments::mxvk>("mxvm_gfx_" #function),
#include "api.def"
#undef GFX_API
    };
    return find_export(name, exports);
}
