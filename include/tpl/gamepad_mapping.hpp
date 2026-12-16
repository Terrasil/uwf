#pragma once
#include <tpl/gamepad.hpp>
#include <tpl/joystick.hpp>
#include <bit>
namespace tpl {
// Runtime bindings use device-native codes, resolved to indices once, with no model names.
// Each standard semantic control can be mapped to one raw control. Unknown/unmapped controls
// remain accessible through Joystick. The mapping is valid for a stable layout/order.
struct RuntimeGamepadMapping {
    std::span<const ButtonBinding<GamepadButton>> buttons{};
    std::span<const AxisBinding<GamepadAxis>> axes{};
};
class PreparedGamepadMapping {
    static constexpr auto missing=std::numeric_limits<std::size_t>::max();
    struct Binding {std::size_t index=missing;std::uint32_t code{};bool invert{};};
    std::array<Binding,32> buttons_{};
    std::array<Binding,6> axes_{};
    template<class T> static constexpr std::size_t locate(std::span<const T> values,std::uint32_t code) noexcept {for(std::size_t i=0;i<values.size();++i)if(values[i].code==code)return i;return missing;}
public:
    [[nodiscard]] static constexpr Result<PreparedGamepadMapping> prepare(RuntimeGamepadMapping m,std::span<const NativeButton> buttons,std::span<const JoystickAxis> axes) noexcept {
        PreparedGamepadMapping p;
        for(auto b:m.buttons){auto flag=static_cast<std::uint32_t>(b.semantic);if(!std::has_single_bit(flag))return std::unexpected(Status{Error::invalid_argument});auto i=std::countr_zero(flag);auto at=locate(buttons,b.native_code);if(at==missing||p.buttons_[i].index!=missing)return std::unexpected(Status{Error::invalid_argument});p.buttons_[i]={at,b.native_code,false};}
        for(auto a:m.axes){auto i=static_cast<std::size_t>(a.semantic);if(i>=p.axes_.size())return std::unexpected(Status{Error::invalid_argument});auto at=locate(axes,a.native_code);if(at==missing||p.axes_[i].index!=missing||axes[at].maximum<=axes[at].minimum)return std::unexpected(Status{Error::invalid_argument});p.axes_[i]={at,a.native_code,a.invert};}
        return p;
    }
    [[nodiscard]] constexpr Result<GamepadState> read(std::span<const NativeButton> buttons,std::span<const JoystickAxis> axes,std::uint32_t packet=0)const noexcept {
        GamepadState s{};s.connected=true;s.packet=packet;
        for(std::size_t i=0;i<buttons_.size();++i){auto b=buttons_[i];if(b.index==missing)continue;if(b.index>=buttons.size()||buttons[b.index].code!=b.code)return std::unexpected(Status{Error::invalid_argument});if(buttons[b.index].down)s.buttons|=std::uint32_t{1}<<i;}
        for(std::size_t i=0;i<axes_.size();++i){auto b=axes_[i];if(b.index==missing)continue;if(b.index>=axes.size()||axes[b.index].code!=b.code)return std::unexpected(Status{Error::invalid_argument});auto a=axes[b.index];auto n=normalize_axis(a.value,a.minimum,a.maximum,b.invert);if(!n)return std::unexpected(Status{Error::invalid_argument});
            const float centered=*n*2.f-1.f;const auto v=static_cast<std::int16_t>(centered<0?centered*32768.f:centered*32767.f);const auto trigger=static_cast<std::uint8_t>(*n*255.f+0.5f);
            switch(static_cast<GamepadAxis>(i)){case GamepadAxis::left_x:s.lx=v;break;case GamepadAxis::left_y:s.ly=v;break;case GamepadAxis::right_x:s.rx=v;break;case GamepadAxis::right_y:s.ry=v;break;case GamepadAxis::left_trigger:s.lt=trigger;break;case GamepadAxis::right_trigger:s.rt=trigger;break;}
        }return s;
    }
};
}
