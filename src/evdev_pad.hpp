#pragma once
// Internal Linux gamepad state machine. No fd/syscall ownership here.
#include <uwf/gamepad.hpp>
#include <linux/input.h>
namespace uwf::detail {
struct EvdevAxis {std::int32_t min{},max{},value{};bool valid{};};
inline constexpr std::array<unsigned,8> evdev_axes{ABS_X,ABS_Y,ABS_RX,ABS_RY,ABS_Z,ABS_RZ,ABS_HAT0X,ABS_HAT0Y};
constexpr std::uint32_t evdev_button(unsigned k) noexcept {
    switch(k){
    case BTN_SOUTH:return static_cast<unsigned>(PadButton::south);
    case BTN_EAST:return static_cast<unsigned>(PadButton::east);
    case BTN_WEST:return static_cast<unsigned>(PadButton::west);
    case BTN_NORTH:return static_cast<unsigned>(PadButton::north);
    case BTN_TL:return static_cast<unsigned>(PadButton::left_shoulder);
    case BTN_TR:return static_cast<unsigned>(PadButton::right_shoulder);
    case BTN_SELECT:return static_cast<unsigned>(PadButton::back);
    case BTN_START:return static_cast<unsigned>(PadButton::start);
    case BTN_THUMBL:return static_cast<unsigned>(PadButton::left_stick);
    case BTN_THUMBR:return static_cast<unsigned>(PadButton::right_stick);
    case BTN_C:return static_cast<unsigned>(PadButton::c);
    case BTN_Z:return static_cast<unsigned>(PadButton::z);
    case BTN_MODE:return static_cast<unsigned>(PadButton::guide);
    case BTN_TL2:return static_cast<unsigned>(PadButton::left_trigger_button);
    case BTN_TR2:return static_cast<unsigned>(PadButton::right_trigger_button);
    case BTN_DPAD_UP:return static_cast<unsigned>(PadButton::up);
    case BTN_DPAD_DOWN:return static_cast<unsigned>(PadButton::down);
    case BTN_DPAD_LEFT:return static_cast<unsigned>(PadButton::left);
    case BTN_DPAD_RIGHT:return static_cast<unsigned>(PadButton::right);
    default:return 0;
    }
}
constexpr std::int16_t evdev_signed_axis(EvdevAxis a,bool invert=false) noexcept {
    if(!a.valid||a.max<=a.min)return 0;
    auto v=std::clamp<std::int64_t>(a.value,a.min,a.max);
    auto center=(std::int64_t(a.min)+a.max+1)/2;
    auto s=v>=center?(v-center)*32767/std::max<std::int64_t>(1,a.max-center):(v-center)*32768/std::max<std::int64_t>(1,center-a.min);
    if(invert)s=std::clamp<std::int64_t>(-s,-32768,32767);
    return static_cast<std::int16_t>(s);
}
constexpr std::uint8_t evdev_trigger(EvdevAxis a) noexcept {
    if(!a.valid||a.max<=a.min)return 0;
    return static_cast<std::uint8_t>((std::clamp<std::int64_t>(a.value,a.min,a.max)-a.min)*255/(std::int64_t(a.max)-a.min));
}
class EvdevPadState {
    std::array<EvdevAxis,8> axes_{};
    std::uint32_t digital_{};
    GamepadState state_{};
    std::uint8_t dirty_{},lt_{},rt_{};
    bool digital_dirty_{},recovering_=true,waiting_boundary_{};
    void commit() noexcept {
        if(!dirty_&&!digital_dirty_&&state_.connected)return;
        auto s=state_;s.connected=true;
        if(dirty_&1)s.lx=evdev_signed_axis(axes_[0]);
        if(dirty_&2)s.ly=evdev_signed_axis(axes_[1],true);
        if(dirty_&4)s.rx=evdev_signed_axis(axes_[2]);
        if(dirty_&8)s.ry=evdev_signed_axis(axes_[3],true);
        if(dirty_&16)lt_=evdev_trigger(axes_[4]);
        if(dirty_&32)rt_=evdev_trigger(axes_[5]);
        s.buttons=digital_;
        const auto x=axes_[6],y=axes_[7];
        if(x.valid)s.buttons|=x.value<0?4u:x.value>0?8u:0u;
        if(y.valid)s.buttons|=y.value<0?1u:y.value>0?2u:0u;
        s.lt=digital_&static_cast<unsigned>(PadButton::left_trigger_button)?255:lt_;
        s.rt=digital_&static_cast<unsigned>(PadButton::right_trigger_button)?255:rt_;
        s.packet+=!state_.connected||s.buttons!=state_.buttons||s.lx!=state_.lx||s.ly!=state_.ly||s.rx!=state_.rx||s.ry!=state_.ry||s.lt!=state_.lt||s.rt!=state_.rt;
        state_=s;dirty_=0;digital_dirty_=false;
    }
public:
    [[nodiscard]] const GamepadState& state()const noexcept{return state_;}
    [[nodiscard]] bool recovery_needed()const noexcept{return recovering_;}
    [[nodiscard]] bool can_resynchronize()const noexcept{return recovering_&&!waiting_boundary_;}
    void snapshot(std::array<EvdevAxis,8> axes,std::uint32_t digital) noexcept {
        axes_=axes;digital_=digital;dirty_=255;digital_dirty_=true;recovering_=false;waiting_boundary_=false;commit();
    }
    void event(unsigned type,unsigned code,std::int32_t value) noexcept {
        if(type==EV_SYN&&code==SYN_DROPPED){recovering_=true;waiting_boundary_=true;dirty_=0;digital_dirty_=false;return;}
        if(recovering_){if(type==EV_SYN&&code==SYN_REPORT)waiting_boundary_=false;return;}
        if(type==EV_SYN&&code==SYN_REPORT){commit();return;}
        if(type==EV_KEY){
            const auto mask=evdev_button(code);if(!mask||(value!=0&&value!=1))return;
            const auto next=value?digital_|mask:digital_&~mask;digital_dirty_|=next!=digital_;digital_=next;return;
        }
        if(type!=EV_ABS)return;
        // Only standard semantic axes are cached. Raw Joystick retains arbitrary axes.
        unsigned i;
        switch(code){case ABS_X:i=0;break;case ABS_Y:i=1;break;case ABS_RX:i=2;break;case ABS_RY:i=3;break;case ABS_Z:i=4;break;case ABS_RZ:i=5;break;case ABS_HAT0X:i=6;break;case ABS_HAT0Y:i=7;break;default:return;}
        auto& a=axes_[i];if(a.valid&&a.value!=value){a.value=value;dirty_|=static_cast<std::uint8_t>(1u<<i);}
    }
};
}
