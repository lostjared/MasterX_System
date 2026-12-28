#include "cstd.h"
#include "../native_call.hpp"

void cstd_shutdown() noexcept;

extern "C" void mxvm_native_shutdown_v1() noexcept {
    cstd_shutdown();
}

extern "C" mxvm::NativeInvoke mxvm_native_lookup_v1(const char *name) noexcept {
    using namespace mxvm::native;
    static constexpr Export exports[] = {
        bind<&cstd_ready>("mxvm_cstd_cstd_ready"),
        bind<&cstd_dir_path_text>("mxvm_cstd_cstd_dir_path_text"),
#define CSTD_API(result, function, params, args, slot) bind<&function, Arguments::mxvk>("mxvm_cstd_" #function),
#include "api.def"
#undef CSTD_API
    };
    return find_export(name, exports);
}
