#pragma once
#include <uwf/gamepad.hpp>
#include <uwf/joystick.hpp>
#include <bit>
namespace uwf {
// Resolve native codes once; read only bound controls. Native button/axis/hat
// indices are not limited by the standard semantic gamepad vocabulary.
struct GamepadHatBinding {GamepadButton semantic{};std::uint32_t index{};JoystickHat direction{};};
struct GamepadAxisButtonBinding {GamepadButton semantic{};std::uint32_t native_code{};std::int32_t threshold{};bool greater_equal=true;};
struct RuntimeGamepadMapping {
    std::span<const ButtonBinding<GamepadButton>> buttons{};
    std::span<const AxisBinding<GamepadAxis>> axes{};
    std::span<const GamepadHatBinding> hats{};
    std::span<const GamepadAxisButtonBinding> axis_buttons{};
};
class PreparedGamepadMapping {
    static constexpr auto missing=std::numeric_limits<std::size_t>::max();
    // One digital source per semantic: compact storage reused for raw buttons,
    // hats and axis thresholds; no heap, unused entries never visited.
    struct Digital {std::size_t index{};std::uint32_t code{};std::int32_t threshold{};};
    struct Axis {std::size_t index{};std::uint32_t code{};bool invert{};};
    std::array<Digital,32> buttons_{};
    std::array<Axis,6> axes_{};
    std::uint32_t button_mask_{},axis_mask_{},hat_mask_{},axis_button_mask_{},less_mask_{};
    template<class T> static constexpr std::size_t locate(std::span<const T> values,std::uint32_t code) noexcept {
        for(std::size_t i=0;i<values.size();++i)if(values[i].code==code)return i;return missing;
    }
    [[nodiscard]] constexpr bool free_button(std::uint32_t flag)const noexcept {
        return std::has_single_bit(flag)&&!((button_mask_|hat_mask_|axis_button_mask_)&flag);
    }
public:
    [[nodiscard]] static constexpr Result<PreparedGamepadMapping> prepare(RuntimeGamepadMapping m,std::span<const NativeButton> buttons,std::span<const JoystickAxis> axes,std::size_t hat_count=0) noexcept {
        PreparedGamepadMapping p;
        for(auto b:m.buttons){
            const auto flag=static_cast<std::uint32_t>(b.semantic);if(!p.free_button(flag))return std::unexpected(Status{Error::invalid_argument});
            const auto at=locate(buttons,b.native_code);if(at==missing)return std::unexpected(Status{Error::invalid_argument});
            p.buttons_[std::countr_zero(flag)]={at,b.native_code,0};p.button_mask_|=flag;
        }
        for(auto a:m.axes){
            const auto i=static_cast<std::size_t>(a.semantic);if(i>=p.axes_.size())return std::unexpected(Status{Error::invalid_argument});
            const auto flag=std::uint32_t{1}<<i;const auto at=locate(axes,a.native_code);
            if(at==missing||(p.axis_mask_&flag)||axes[at].maximum<=axes[at].minimum)return std::unexpected(Status{Error::invalid_argument});
            p.axes_[i]={at,a.native_code,a.invert};p.axis_mask_|=flag;
        }
        for(auto b:m.hats){
            const auto flag=static_cast<std::uint32_t>(b.semantic),direction=static_cast<unsigned>(b.direction);
            if(!p.free_button(flag)||!direction||direction>15||(direction&5)==5||(direction&10)==10||b.index>=hat_count)return std::unexpected(Status{Error::invalid_argument});
            p.buttons_[std::countr_zero(flag)]={b.index,direction,0};p.hat_mask_|=flag;
        }
        for(auto b:m.axis_buttons){
            const auto flag=static_cast<std::uint32_t>(b.semantic);
            if(!p.free_button(flag))return std::unexpected(Status{Error::invalid_argument});
            auto at=locate(axes,b.native_code);if(at==missing||b.threshold<axes[at].minimum||b.threshold>axes[at].maximum)return std::unexpected(Status{Error::invalid_argument});
            p.buttons_[std::countr_zero(flag)]={at,b.native_code,b.threshold};p.axis_button_mask_|=flag;if(!b.greater_equal)p.less_mask_|=flag;
        }
        return p;
    }
    [[nodiscard]] constexpr Result<GamepadState> read(std::span<const NativeButton> buttons,std::span<const JoystickAxis> axes,std::uint32_t packet=0,std::span<const JoystickHat> hats={})const noexcept {
        GamepadState s{};s.connected=true;s.packet=packet;
        for(auto mask=button_mask_;mask;mask&=mask-1){const auto i=std::countr_zero(mask);const auto b=buttons_[i];
            if(b.index>=buttons.size()||buttons[b.index].code!=b.code)return std::unexpected(Status{Error::invalid_argument});
            if(buttons[b.index].down)s.buttons|=std::uint32_t{1}<<i;
        }
        for(auto mask=hat_mask_;mask;mask&=mask-1){const auto i=std::countr_zero(mask);const auto b=buttons_[i];
            if(b.index>=hats.size())return std::unexpected(Status{Error::invalid_argument});
            if((static_cast<unsigned>(hats[b.index])&b.code)==b.code)s.buttons|=std::uint32_t{1}<<i;
        }
        for(auto mask=axis_button_mask_;mask;mask&=mask-1){const auto i=std::countr_zero(mask);const auto b=buttons_[i];const auto flag=std::uint32_t{1}<<i;
            if(b.index>=axes.size()||axes[b.index].code!=b.code||b.threshold<axes[b.index].minimum||b.threshold>axes[b.index].maximum)return std::unexpected(Status{Error::invalid_argument});
            if((less_mask_&flag)?axes[b.index].value<=b.threshold:axes[b.index].value>=b.threshold)s.buttons|=flag;
        }
        for(auto mask=axis_mask_;mask;mask&=mask-1){const auto i=std::countr_zero(mask);const auto b=axes_[i];
            if(b.index>=axes.size()||axes[b.index].code!=b.code)return std::unexpected(Status{Error::invalid_argument});
            const auto a=axes[b.index];auto n=normalize_axis(a.value,a.minimum,a.maximum,b.invert);if(!n)return std::unexpected(Status{Error::invalid_argument});
            const float centered=*n*2.f-1.f;const auto v=static_cast<std::int16_t>(centered<0?centered*32768.f:centered*32767.f);const auto trigger=static_cast<std::uint8_t>(*n*255.f+0.5f);
            switch(static_cast<GamepadAxis>(i)){case GamepadAxis::left_x:s.lx=v;break;case GamepadAxis::left_y:s.ly=v;break;case GamepadAxis::right_x:s.rx=v;break;case GamepadAxis::right_y:s.ry=v;break;case GamepadAxis::left_trigger:s.lt=trigger;break;case GamepadAxis::right_trigger:s.rt=trigger;break;}
        }
        return s;
    }
};
}
