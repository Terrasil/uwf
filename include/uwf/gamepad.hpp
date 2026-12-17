#pragma once
#include <uwf/buttons.hpp>
namespace uwf {
// Common fast semantic flags. Legacy XInput-compatible values are preserved. Raw buttons use native codes, not this mask.
enum class PadButton : std::uint32_t {
    up=0x0001, down=0x0002, left=0x0004, right=0x0008,
    start=0x0010, back=0x0020, left_stick=0x0040, right_stick=0x0080,
    left_shoulder=0x0100, right_shoulder=0x0200,
    a=0x1000, b=0x2000, x=0x4000, y=0x8000,
    south=a,east=b,west=x,north=y,
    guide=1u<<16, left_trigger_button=1u<<17,right_trigger_button=1u<<18,
    touchpad=1u<<19,share=1u<<20,misc1=1u<<21,misc2=1u<<22,misc3=1u<<23,
    paddle_left1=1u<<24,paddle_left2=1u<<25,paddle_right1=1u<<26,paddle_right2=1u<<27,
    capture=1u<<28, microphone=1u<<29, c=1u<<30, z=1u<<31
};
using GamepadButton=PadButton;
struct GamepadState {
    bool connected{};
    std::uint32_t buttons{};
    std::int16_t lx{},ly{},rx{},ry{};
    std::uint8_t lt{},rt{};
    std::uint32_t packet{};
    [[nodiscard]] constexpr bool down(PadButton b) const noexcept { return (buttons & static_cast<std::uint32_t>(b))!=0; }
    [[nodiscard]] constexpr bool pressed(PadButton b, const GamepadState& previous) const noexcept { return connected && down(b) && !previous.down(b); }
    [[nodiscard]] constexpr bool released(PadButton b, const GamepadState& previous) const noexcept { return connected && previous.connected && !down(b) && previous.down(b); }
    [[nodiscard]] static constexpr float axis(std::int16_t value) noexcept {return value<0 ? value/32768.f : value/32767.f;}
    [[nodiscard]] constexpr std::optional<float> axis(GamepadAxis a) const noexcept {if(!connected)return {};switch(a){case GamepadAxis::left_x:return axis(lx);case GamepadAxis::left_y:return axis(ly);case GamepadAxis::right_x:return axis(rx);case GamepadAxis::right_y:return axis(ry);case GamepadAxis::left_trigger:return lt/255.f;case GamepadAxis::right_trigger:return rt/255.f;}return {};}
};
// Explicit opt-in; no polling, allocation or synchronization in Platform::update().
// One owner thread. Caller chooses sampling cadence and dead zones.
class Gamepads {
    bool initialized_{};
    void* native_{};
    struct Provider { void* context{}; std::uint32_t (*count)(void*) noexcept{}; Result<GamepadState> (*read)(void*,std::uint32_t) noexcept{}; Status (*rumble)(void*,std::uint32_t,std::uint16_t,std::uint16_t) noexcept{}; Result<std::size_t> (*raw_buttons)(void*,std::uint32_t,std::span<NativeButton>) noexcept{}; };
    Provider provider_{};
public:
    Gamepads()=default;
    Gamepads(const Gamepads&)=delete;
    Gamepads& operator=(const Gamepads&)=delete;
    ~Gamepads()=default; // explicit shutdown
    [[nodiscard]] Status init() noexcept;
    // Host-driven platform integration (e.g. Android InputDevice callbacks).
    [[nodiscard]] Status init_provider(void* context, std::uint32_t (*count)(void*) noexcept, Result<GamepadState> (*read)(void*,std::uint32_t) noexcept, Status (*rumble)(void*,std::uint32_t,std::uint16_t,std::uint16_t) noexcept=nullptr, Result<std::size_t> (*raw_buttons)(void*,std::uint32_t,std::span<NativeButton>) noexcept=nullptr) noexcept;
    [[nodiscard]] Status refresh() noexcept;
    [[nodiscard]] std::uint32_t count() const noexcept;
    void shutdown() noexcept;
    [[nodiscard]] Result<GamepadState> read(std::uint32_t index) const noexcept;
    // Empty span is a size query; raw backend code namespace, not semantic flags.
    [[nodiscard]] Result<std::size_t> raw_buttons(std::uint32_t index,std::span<NativeButton> output={}) const noexcept;
    [[nodiscard]] Status rumble(std::uint32_t index,std::uint16_t low,std::uint16_t high) const noexcept;
    static constexpr std::uint32_t slot_count=4; // XInput API limit, not a general device limit
};
}
