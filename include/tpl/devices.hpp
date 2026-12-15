#pragma once
#include <tpl/platform.hpp>
#include <optional>

namespace tpl {
// An OS input interface can implement more than one device class.
// This is an interface inventory, not a deduplicated physical-device list.
enum class DeviceKind : std::uint16_t {
    unknown=0, keyboard=1, mouse=2, gamepad=4, joystick=8,
    touchpad=16, touchscreen=32, pen=64, multitouch=128, hid=256
};
[[nodiscard]] constexpr DeviceKind operator|(DeviceKind a, DeviceKind b) noexcept {
    return static_cast<DeviceKind>(static_cast<unsigned>(a)|static_cast<unsigned>(b));
}
constexpr DeviceKind& operator|=(DeviceKind& a, DeviceKind b) noexcept {return a=a|b;}
[[nodiscard]] constexpr bool has_kind(DeviceKind kinds, DeviceKind kind) noexcept {
    return kind!=DeviceKind::unknown && (static_cast<unsigned>(kinds)&static_cast<unsigned>(kind))==static_cast<unsigned>(kind);
}
enum class DeviceAccess : std::uint8_t {unknown, readable, not_readable};
enum class DeviceNameSource : std::uint8_t { unknown, hardware, system };
struct DeviceInfo {
    DeviceKind kinds{};
    std::string_view name{}, path{}; // UTF-8, borrowed for the visitor call only
    std::uintptr_t native_id{}; // optional, backend-local and not a persistent ID
    std::optional<std::uint32_t> vendor_id{}, product_id{}, usage_page{}, usage{};
    std::optional<std::uint32_t> button_count{}, key_count{}, function_key_count{}, sample_rate{};
    DeviceAccess access{};
    DeviceNameSource name_source{}; // actual API source, never a compiled product-name table
};
using DeviceVisitor=bool(*)(void*,const DeviceInfo&) noexcept;
// Explicit, synchronous inventory. No background thread, persistent cache, logging,
// exclusive grab or polling in Platform::update(). Return false to stop successfully.
// Call on a suitable application thread; native permission and sandbox rules apply.
// Missing properties are empty optionals/views. On unsupported platforms returns
// Error::unsupported. A successful empty inventory is distinct from an error.
[[nodiscard]] Status enumerate_devices(DeviceVisitor visitor,void* context=nullptr) noexcept;
// Android host passes its current thread's JNIEnv* (opaque here). No Java VM is
// retained and no native Android headers leak into the application-facing API.
[[nodiscard]] Status enumerate_android_devices(void* jni_env,DeviceVisitor visitor,void* context=nullptr) noexcept;
}
