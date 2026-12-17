#pragma once
#include <uwf/platform.hpp>
namespace uwf {
// Compile-time binding table. Key codes use the common USB HID physical key values.
struct Binding {std::uint32_t action,key;std::uint32_t required_modifier_key=UINT32_MAX;};
template<Binding... B> struct ActionMap {
    static_assert(((B.key<Input::key_capacity && (B.required_modifier_key<Input::key_capacity||B.required_modifier_key==UINT32_MAX))&&...));
    static constexpr std::array<Binding,sizeof...(B)> bindings{B...};
    template<std::uint32_t Action> [[nodiscard]] static constexpr bool active(const Input& input) noexcept {
        return ((B.action==Action && input.key(B.key) && (B.required_modifier_key==UINT32_MAX||input.key(B.required_modifier_key)))||...);
    }
};
}
