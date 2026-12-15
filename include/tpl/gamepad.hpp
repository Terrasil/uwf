#pragma once
#include <tpl/platform.hpp>
namespace tpl {
// Standard XInput layout; masks do not require translation on Windows.
enum class PadButton : std::uint16_t {
    up=0x0001, down=0x0002, left=0x0004, right=0x0008,
    start=0x0010, back=0x0020, left_stick=0x0040, right_stick=0x0080,
    left_shoulder=0x0100, right_shoulder=0x0200,
    a=0x1000, b=0x2000, x=0x4000, y=0x8000
};
struct GamepadState {
    bool connected{};
    std::uint16_t buttons{};
    std::int16_t lx{},ly{},rx{},ry{};
    std::uint8_t lt{},rt{};
    std::uint32_t packet{};
    [[nodiscard]] constexpr bool down(PadButton b) const noexcept { return (buttons & static_cast<std::uint16_t>(b))!=0; }
    [[nodiscard]] constexpr bool pressed(PadButton b, const GamepadState& previous) const noexcept { return connected && down(b) && !previous.down(b); }
    [[nodiscard]] constexpr bool released(PadButton b, const GamepadState& previous) const noexcept { return connected && previous.connected && !down(b) && previous.down(b); }
    [[nodiscard]] static constexpr float axis(std::int16_t value) noexcept {return value<0 ? value/32768.f : value/32767.f;}
};
// Explicit opt-in; no polling, allocation or synchronization in Platform::update().
// One owner thread. Caller chooses sampling cadence and dead zones.
class Gamepads {
    bool initialized_{};
    void* native_{};
    struct Provider { void* context{}; std::uint32_t (*count)(void*) noexcept{}; Result<GamepadState> (*read)(void*,std::uint32_t) noexcept{}; Status (*rumble)(void*,std::uint32_t,std::uint16_t,std::uint16_t) noexcept{}; };
    Provider provider_{};
public:
    Gamepads()=default;
    Gamepads(const Gamepads&)=delete;
    Gamepads& operator=(const Gamepads&)=delete;
    ~Gamepads()=default; // explicit shutdown
    [[nodiscard]] Status init() noexcept;
    // Host-driven platform integration (e.g. Android InputDevice callbacks).
    [[nodiscard]] Status init_provider(void* context, std::uint32_t (*count)(void*) noexcept, Result<GamepadState> (*read)(void*,std::uint32_t) noexcept, Status (*rumble)(void*,std::uint32_t,std::uint16_t,std::uint16_t) noexcept=nullptr) noexcept;
    [[nodiscard]] Status refresh() noexcept;
    [[nodiscard]] std::uint32_t count() const noexcept;
    void shutdown() noexcept;
    [[nodiscard]] Result<GamepadState> read(std::uint32_t index) const noexcept;
    [[nodiscard]] Status rumble(std::uint32_t index,std::uint16_t low,std::uint16_t high) const noexcept;
    static constexpr std::uint32_t slot_count=4; // XInput API limit, not a general device limit
};
}
