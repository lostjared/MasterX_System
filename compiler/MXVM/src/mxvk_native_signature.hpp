#pragma once

#include "../modules/mxvk/mxvk.h"

#include <array>
#include <cstddef>
#include <span>
#include <string_view>
#include <type_traits>
#include <unordered_map>

namespace mxvm::native {

enum class RealType { none, single, double_precision };

struct MxvkParameter {
    RealType real;
    std::size_t size;
};

struct MxvkSignature {
    std::span<const MxvkParameter> parameters;
    bool float_result;
    bool int_result;
};

template <typename T>
inline constexpr RealType real_type = std::is_same_v<T, float> ? RealType::single
    : std::is_same_v<T, double> ? RealType::double_precision : RealType::none;

template <typename... Args>
inline constexpr std::array<MxvkParameter, sizeof...(Args)> mxvk_parameters{{
    {real_type<Args>, std::is_pointer_v<Args> ? 8 : sizeof(Args)}...
}};

template <typename Result, typename... Args>
constexpr MxvkSignature mxvk_signature(Result (*)(Args...)) {
    return {mxvk_parameters<Args...>, std::is_same_v<Result, float>,
            std::is_same_v<Result, int>};
}

// Use the same C prototypes as the MXVK bridge and interpreter.
inline const MxvkSignature *find_mxvk_signature(std::string_view name) {
    static const std::unordered_map<std::string_view, MxvkSignature> signatures{
#define MXVK_SIGNATURE(name) {#name, mxvk_signature(static_cast<decltype(&::name)>(nullptr))},
#define MXVK_VALUE_SIGNATURE(ret, name, args, call_args) MXVK_SIGNATURE(name)
        MXVK_API_RET(MXVK_VALUE_SIGNATURE)
#undef MXVK_VALUE_SIGNATURE
#define MXVK_VOID_SIGNATURE(name, args, call_args) MXVK_SIGNATURE(name)
        MXVK_API_VOID(MXVK_VOID_SIGNATURE)
#undef MXVK_VOID_SIGNATURE
        MXVK_SIGNATURE(mxvk_console_line)
        MXVK_SIGNATURE(mxvk_console_text_equal)
#undef MXVK_SIGNATURE
    };
    const auto found = signatures.find(name);
    return found == signatures.end() ? nullptr : &found->second;
}

} // namespace mxvm::native
