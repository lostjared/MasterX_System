#pragma once

#include "../modules/mxvk/mxvk.h"
#include "../modules/gfx/gfx.h"
#include "../modules/cstd/cstd.h"

#include <array>
#include <cstddef>
#include <span>
#include <string_view>
#include <type_traits>
#include <unordered_map>

namespace mxvm::native {

enum class RealType { none, single, double_precision };

struct NativeParameter {
    RealType real;
    std::size_t size;
};

struct CallSignature {
    std::span<const NativeParameter> parameters;
    bool float_result;
    bool int_result;
};

template <typename T>
inline constexpr RealType real_type = std::is_same_v<T, float> ? RealType::single
    : std::is_same_v<T, double> ? RealType::double_precision : RealType::none;

template <typename... Args>
inline constexpr std::array<NativeParameter, sizeof...(Args)> call_parameters{{
    {real_type<Args>, std::is_pointer_v<Args> ? 8 : sizeof(Args)}...
}};

template <typename Result, typename... Args>
constexpr CallSignature call_signature(Result (*)(Args...)) {
    return {call_parameters<Args...>, std::is_same_v<Result, float>,
            std::is_same_v<Result, int>};
}

// Use the same C prototypes as the graphics bridges and interpreter.
inline const CallSignature *find_graphics_signature(std::string_view name) {
    static const std::unordered_map<std::string_view, CallSignature> signatures{
#define GRAPHICS_SIGNATURE(name) {#name, call_signature(static_cast<decltype(&::name)>(nullptr))},
#define MXVK_VALUE_SIGNATURE(ret, name, args, call_args) GRAPHICS_SIGNATURE(name)
        MXVK_API_RET(MXVK_VALUE_SIGNATURE)
#undef MXVK_VALUE_SIGNATURE
#define MXVK_VOID_SIGNATURE(name, args, call_args) GRAPHICS_SIGNATURE(name)
        MXVK_API_VOID(MXVK_VOID_SIGNATURE)
#undef MXVK_VOID_SIGNATURE
        GRAPHICS_SIGNATURE(mxvk_console_line)
        GRAPHICS_SIGNATURE(mxvk_console_text_equal)
#define GFX_API(result, name, params, args, slot) GRAPHICS_SIGNATURE(name)
#include "../modules/gfx/api.def"
#undef GFX_API
#define CSTD_API(result, name, params, args, slot) GRAPHICS_SIGNATURE(name)
#include "../modules/cstd/api.def"
#undef CSTD_API
#undef GRAPHICS_SIGNATURE
    };
    const auto found = signatures.find(name);
    return found == signatures.end() ? nullptr : &found->second;
}

} // namespace mxvm::native
