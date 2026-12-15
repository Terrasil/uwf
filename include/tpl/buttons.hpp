#pragma once
#include <tpl/input_types.hpp>
namespace tpl {
// Semantic names are independent of device model and are not hardware indices.
enum class WheelButton : std::uint16_t { shift_up,shift_down,horn,ignition,starter,pit_limiter,drs,ers,menu,back,dpad_up,dpad_down,dpad_left,dpad_right,gear_reverse,gear_neutral,gear1,gear2,gear3,gear4,gear5,gear6,gear7,gear8,gear9,gear10 };
enum class FlightButton : std::uint16_t { trigger,secondary_trigger,fire,weapon_release,pickle,push_to_talk,autopilot,trim_up,trim_down,trim_left,trim_right,flaps_up,flaps_down,gear_up,gear_down,brake,airbrake,hat_up,hat_down,hat_left,hat_right,mode1,mode2,mode3 };
enum class JoystickControl : std::uint16_t { trigger,thumb,thumb2,top,top2,pinkie,base1,base2,base3,base4,base5,base6,select,start,mode };
struct NativeButton {std::uint32_t code{};bool down{};};
template<class Semantic> requires std::is_enum_v<Semantic>
struct ButtonBinding {Semantic semantic{};std::uint32_t native_code{};};
// Empty optional means unavailable/unmapped, not released. Caller supplies the mapping.
template<class Semantic> [[nodiscard]] constexpr std::optional<bool> mapped_button(std::span<const NativeButton> buttons,ButtonBinding<Semantic> binding) noexcept {
    for(auto b:buttons)if(b.code==binding.native_code)return b.down;
    return {};
}
template<class Semantic> [[nodiscard]] constexpr std::optional<bool> mapped_button(std::span<const NativeButton> buttons,std::span<const ButtonBinding<Semantic>> bindings,Semantic semantic) noexcept {
    bool found=false;for(auto b:bindings)if(b.semantic==semantic){auto value=mapped_button(buttons,b);if(value){found=true;if(*value)return true;}}if(found)return false;return {};
}
// All codes in each domain are independent; the same number on a mouse and keyboard is not the same control.
enum class ButtonDomain : std::uint8_t { key, native_key, mouse, native_mouse, gamepad, joystick, wheel, flight, pen, hid };
struct ButtonId {ButtonDomain domain{};std::uint32_t code{};constexpr bool operator==(const ButtonId&)const noexcept=default;};
struct ButtonChange {ButtonId id{};bool down{};};
[[nodiscard]] constexpr std::optional<ButtonChange> button_change(const Event& event) noexcept {
    switch(event.type){
    case EventType::key_down:case EventType::key_up:
        return ButtonChange{{event.code?ButtonDomain::key:ButtonDomain::native_key,event.code?event.code:static_cast<std::uint32_t>(event.native)},event.type==EventType::key_down};
    case EventType::mouse_down:case EventType::mouse_up:
        return ButtonChange{{ButtonDomain::mouse,event.code},event.type==EventType::mouse_down};
    default:return {};
    }
}
// Optional per-window or per-device state. Sparse held controls, no artificial capacity limit.
// Local storage covers typical chords. No allocation until reserve/growth, no polling or locking.
// Consume events in order in hybrid/events mode; use one instance per window/device.
class ButtonState {
    detail::Buffer<ButtonId,16> held_;
public:
    [[nodiscard]] Status reserve(std::size_t count) noexcept {return held_.reserve(count)?Status{}:Status{Error::out_of_memory};}
    [[nodiscard]] bool down(ButtonId id) const noexcept {for(auto b:held_.view())if(b==id)return true;return false;}
    [[nodiscard]] bool down(Key k)const noexcept {return k!=Key::unknown&&down({ButtonDomain::key,static_cast<std::uint32_t>(k)});}
    [[nodiscard]] bool down(MouseButton b)const noexcept {return down({ButtonDomain::mouse,static_cast<std::uint32_t>(b)});}
    [[nodiscard]] std::span<const ButtonId> held()const noexcept{return held_.view();}
    void clear()noexcept{held_.clear();}
    [[nodiscard]] Status set(ButtonId id,bool value)noexcept{
        auto current=held_.view();for(std::size_t i=0;i<current.size();++i)if(current[i]==id){if(!value)held_.erase(i);return {};}
        return !value||held_.push(id)?Status{}:Status{Error::out_of_memory};
    }
    [[nodiscard]] Status apply(Window window,const Event& event)noexcept {
        if(event.window!=window)return {};
        if(event.type==EventType::focus_lost){clear();return {};}
        if(auto change=button_change(event))return set(change->id,change->down);
        return {};
    }
};
// Compile-time binding of arbitrary native button codes. No model database or bit shift.
template<class Semantic, ButtonBinding<Semantic>... Bindings> requires std::is_enum_v<Semantic>
struct ButtonMap {
    static constexpr std::array<ButtonBinding<Semantic>,sizeof...(Bindings)> bindings{Bindings...};
    template<Semantic S> [[nodiscard]] static constexpr std::optional<bool> active(std::span<const NativeButton> buttons) noexcept {return mapped_button(buttons,std::span<const ButtonBinding<Semantic>>(bindings),S);}
};
}
