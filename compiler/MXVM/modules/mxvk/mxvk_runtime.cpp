#include "mxvk.h"
#include "../native_call.hpp"

extern "C" mxvm::NativeInvoke mxvm_native_lookup_v1(const char *name) noexcept {
    using namespace mxvm::native;
#define MXVK_BIND(function) bind<&function, Arguments::mxvk>("mxvm_mxvk_" #function),
    static constexpr Export exports[] = { MXVK_VM_FUNCTIONS(MXVK_BIND) };
#undef MXVK_BIND
    return find_export(name, exports);
}
