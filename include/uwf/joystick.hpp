#pragma once
#include <uwf/buttons.hpp>
#include <uwf/joystick_aux.hpp>
namespace uwf {
// Raw joystick/steering-wheel/HOTAS axes and buttons, independent of gamepad mapping.
struct JoystickAxis {std::uint32_t code{};std::int32_t minimum{},maximum{},value{},flat{},fuzz{};};
template<class Semantic> [[nodiscard]] constexpr std::optional<float> mapped_axis(std::span<const JoystickAxis> axes,AxisBinding<Semantic> binding) noexcept {for(const auto& a:axes)if(a.code==binding.native_code)return normalize_axis(a.value,a.minimum,a.maximum,binding.invert);return {};}
using JoystickButton = NativeButton;
class VirtualJoystick;
struct JoystickInfo {std::uint32_t axes{},buttons{};std::optional<std::uint32_t> vendor_id{},product_id{};std::uint32_t hats{},balls{},touchpads{},sensors{};bool power{};};
// Linux evdev path from enumerate_devices(). No exclusive grab. All arrays are caller-owned.
class Joystick {
    std::intptr_t native_=-1;
    VirtualJoystick* virtual_{};
    std::uint64_t generation_{};
    [[nodiscard]] bool virtual_current()const noexcept;
public:
    Joystick()=default;Joystick(const Joystick&)=delete;Joystick& operator=(const Joystick&)=delete;
    [[nodiscard]] bool is_open()const noexcept{return native_!=-1||virtual_!=nullptr;}
    [[nodiscard]] Status open(std::string_view path) noexcept;
    // Borrowed virtual source: source must outlive the open Joystick. One owner thread.
    [[nodiscard]] Status open(VirtualJoystick&) noexcept;
    [[nodiscard]] Status close() noexcept;
    [[nodiscard]] Result<JoystickInfo> info() const noexcept;
    // Empty span is a size query. Too-small buffers return required element count in Status::native.
    [[nodiscard]] Result<std::size_t> axes(std::span<JoystickAxis> output={}) const noexcept;
    [[nodiscard]] Result<std::size_t> buttons(std::span<JoystickButton> output={}) const noexcept;
    [[nodiscard]] Result<std::size_t> hats(std::span<JoystickHat> output={}) const noexcept;
    // UTF-8 bytes without NUL. Empty span queries size. Native name, not a model table.
    [[nodiscard]] Result<std::size_t> name(std::span<char> output={}) const noexcept;
    // Auxiliary capabilities are currently virtual-source only. Returned view
    // is borrowed until source detach/reattach; do not retain it across mutations.
    [[nodiscard]] Result<const JoystickAuxState*> auxiliary()const noexcept;
    [[nodiscard]] Result<JoystickBall> take_ball(std::uint32_t)noexcept;
    [[nodiscard]] Result<std::size_t> read_auxiliary(std::span<JoystickAuxEvent>)noexcept;
    // Raw hardware events are drained on demand, with no background polling.
    struct Sample {std::uint32_t type{},code{};std::int32_t value{};};
    [[nodiscard]] Result<std::size_t> read(std::span<Sample>) noexcept;
};
}
