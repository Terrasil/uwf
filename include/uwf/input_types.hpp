#pragma once
#include <uwf/platform.hpp>
namespace uwf {
enum class MouseAxis : std::uint8_t { x,y,relative_x,relative_y,scroll_x,scroll_y };
enum class KeyModifier : std::uint8_t { control=1,shift=2,alt=4,super=8 };
enum class GamepadAxis : std::uint8_t { left_x,left_y,right_x,right_y,left_trigger,right_trigger };
enum class WheelAxis : std::uint8_t { steering,accelerator,brake,clutch,handbrake };
enum class FlightAxis : std::uint8_t { roll,pitch,yaw,throttle,throttle2,trim,slider };
enum class JoystickHat : std::uint8_t { centered=0,up=1,right=2,down=4,left=8,up_right=3,down_right=6,down_left=12,up_left=9 };
enum class PenAxis : std::uint8_t { pressure,tilt_x,tilt_y,rotation,distance };
enum class PenButton : std::uint8_t { tip,barrel,secondary,eraser };
enum class TouchPhase : std::uint8_t { down,move,up,cancel };
enum class SensorType : std::uint8_t { accelerometer,gyroscope,magnetometer,orientation,gravity,linear_acceleration,ambient_light };
enum class GestureType : std::uint8_t { pinch,rotate,swipe,pan,tap,long_press };
enum class HapticEffect : std::uint8_t { rumble,constant,periodic,ramp,spring,damper,friction,inertia };
enum class HidUsagePage : std::uint16_t { generic_desktop=1,simulation=2,vr=3,sport=4,game=5,keyboard=7,led=8,button=9,consumer=12,digitizer=13,pid=15,sensors=32 };
// Semantic enums are a vocabulary, not a claim that every backend supports them.
[[nodiscard]] constexpr std::optional<std::int64_t> mouse_axis(const Input& i,MouseAxis a) noexcept {switch(a){case MouseAxis::x:return i.x;case MouseAxis::y:return i.y;case MouseAxis::relative_x:return i.dx;case MouseAxis::relative_y:return i.dy;case MouseAxis::scroll_x:return i.wheel_x;case MouseAxis::scroll_y:return i.wheel_y;}return {};}
[[nodiscard]] constexpr bool modifier(const Input& i,KeyModifier m) noexcept {switch(m){case KeyModifier::control:return i.key(Key::left_control)||i.key(Key::right_control);case KeyModifier::shift:return i.key(Key::left_shift)||i.key(Key::right_shift);case KeyModifier::alt:return i.key(Key::left_alt)||i.key(Key::right_alt);case KeyModifier::super:return i.key(Key::left_gui)||i.key(Key::right_gui);}return false;}
[[nodiscard]] constexpr std::optional<TouchPhase> touch_phase(EventType t) noexcept {switch(t){case EventType::touch_down:return TouchPhase::down;case EventType::touch_move:return TouchPhase::move;case EventType::touch_up:return TouchPhase::up;case EventType::touch_cancel:return TouchPhase::cancel;default:return {};}}
[[nodiscard]] constexpr std::optional<float> pen_axis(const Event& e,PenAxis a) noexcept {if(e.type!=EventType::pen_down&&e.type!=EventType::pen_up&&e.type!=EventType::pen_move&&e.type!=EventType::pen_cancel)return {};auto p=pointer_attributes(e);switch(a){case PenAxis::pressure:if(p.has_pressure)return p.pressure/65535.f;break;case PenAxis::tilt_x:if(p.has_tilt)return p.tilt_x/100.f;break;case PenAxis::tilt_y:if(p.has_tilt)return p.tilt_y/100.f;break;default:break;}return {};}
// Caller-provided raw hardware mappings, selected once outside the hot path.
// Supports unknown models without compiled device-name tables or heap allocations.
template<class Semantic> requires std::is_enum_v<Semantic> struct AxisBinding {Semantic semantic{};std::uint32_t native_code{};bool invert{};};
[[nodiscard]] constexpr std::optional<float> normalize_axis(std::int32_t value,std::int32_t min,std::int32_t max,bool invert=false) noexcept {if(max<=min)return {};auto v=std::clamp(value,min,max);float n=float(std::int64_t(v)-min)/float(std::int64_t(max)-min);return invert?1.f-n:n;}
}
