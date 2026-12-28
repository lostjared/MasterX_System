#include "runtime.hpp"
#include "../native_call.hpp"

extern "C" mxvm::NativeInvoke mxvm_native_lookup_v1(const char *name) noexcept {
    using namespace mxvm::native;
    static constexpr Export exports[] = {
#define LSC_API(result, function, args, slot) bind<&function>("mxvm_lsc_" #function),
#include "api.def"
#undef LSC_API
    };
    return find_export(name, exports);
}
