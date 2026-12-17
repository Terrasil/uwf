#pragma once
#include <uwf/joystick.hpp>
#include <cstring>
#include <memory>
#include <uwf/joystick_aux.hpp>
namespace uwf {
// An application-local joystick. No OS driver, synthetic global input, or thread.
// A single owner publishes changes; readers use the same owner or external synchronization.
// Control indices are dense and chosen by the application, not fixed hardware masks.
enum class VirtualSampleType : std::uint32_t { button=1,axis=3,hat=0x10000 };
struct VirtualJoystickOutput {
    void* context{};
    Status (*rumble)(void*,std::uint16_t,std::uint16_t,std::uint32_t) noexcept{};
    Status (*trigger_rumble)(void*,std::uint16_t,std::uint16_t,std::uint32_t) noexcept{};
    Status (*led)(void*,Rgb) noexcept{};
};
struct VirtualJoystickDesc {
    std::span<const JoystickAxis> axes{};
    std::uint32_t buttons{}, hats{};
    std::optional<std::uint32_t> vendor_id{},product_id{};
    bool events=true;
    std::size_t event_reserve=64;
    std::string_view name{};
    VirtualJoystickOutput output{};
    VirtualAuxDesc auxiliary{};
};
class VirtualJoystick {
    detail::Buffer<JoystickAxis,8> axes_;
    detail::Buffer<JoystickButton,32> buttons_;
    detail::Buffer<JoystickHat,4> hats_;
    detail::Buffer<Joystick::Sample,0> events_;
    std::size_t consumed_{};
    bool attached_{},record_events_{};
    JoystickInfo info_{};
    detail::Buffer<char,64> name_;
    VirtualJoystickOutput output_{};
    std::uint64_t generation_{};
    std::uint32_t packet_{};
    std::unique_ptr<JoystickAuxState> auxiliary_;
    [[nodiscard]] Status enqueue(VirtualSampleType type,std::uint32_t code,std::int32_t value) noexcept {
        if(!record_events_)return {};
        if(consumed_==events_.size()){events_.clear();consumed_=0;}
        else if(consumed_>=events_.size()-consumed_){auto v=events_.view().subspan(consumed_); // overlapping move toward start
            const auto remain=v.size();
            std::memmove(events_.view().data(),v.data(),remain*sizeof(Joystick::Sample));
            events_.truncate(remain);consumed_=0;
        }
        return events_.push({static_cast<std::uint32_t>(type),code,value})?Status{}:Status{Error::out_of_memory};
    }
    template<class T> [[nodiscard]] Result<std::size_t> copy_out(std::span<const T> src,std::span<T> out)const noexcept {
        if(!attached_)return std::unexpected(Status{Error::not_ready});
        if(!out.empty()){if(out.size()<src.size())return std::unexpected(Status{Error::buffer_too_small,static_cast<std::int64_t>(src.size())});std::copy(src.begin(),src.end(),out.begin());}return src.size();
    }
public:
    [[nodiscard]] bool attached()const noexcept{return attached_;}
    [[nodiscard]] std::uint64_t generation()const noexcept{return generation_;}
    [[nodiscard]] std::uint32_t packet()const noexcept{return packet_;}
    [[nodiscard]] std::string_view name()const noexcept{return attached_?std::string_view{name_.view().data(),name_.size()}:std::string_view{};}
    [[nodiscard]] Status rumble(std::uint16_t low,std::uint16_t high,std::uint32_t duration_ms=0) noexcept {
        if(!attached_)return {Error::not_ready};return output_.rumble?output_.rumble(output_.context,low,high,duration_ms):Status{Error::unsupported};
    }
    [[nodiscard]] Status trigger_rumble(std::uint16_t left,std::uint16_t right,std::uint32_t duration_ms=0) noexcept {
        if(!attached_)return {Error::not_ready};return output_.trigger_rumble?output_.trigger_rumble(output_.context,left,right,duration_ms):Status{Error::unsupported};
    }
    [[nodiscard]] Status set_led(Rgb color) noexcept {
        if(!attached_)return {Error::not_ready};return output_.led?output_.led(output_.context,color):Status{Error::unsupported};
    }
    [[nodiscard]] Status attach(VirtualJoystickDesc d) noexcept {
        if(attached_)return {Error::already_initialized};
        if(generation_==UINT64_MAX)return {Error::id_exhausted};
        if(d.name.find('\0')!=d.name.npos||d.axes.size()>UINT32_MAX)return {Error::invalid_argument};
        for(std::size_t i=0;i<d.axes.size();++i){auto a=d.axes[i];if(a.minimum>=a.maximum||a.value<a.minimum||a.value>a.maximum)return {Error::invalid_argument};for(std::size_t j=0;j<i;++j)if(d.axes[j].code==a.code)return {Error::invalid_argument};}
        std::unique_ptr<JoystickAuxState> auxiliary;
        if(d.auxiliary.balls||!d.auxiliary.fingers_per_touchpad.empty()||!d.auxiliary.sensors.empty()||d.auxiliary.power){
            auxiliary.reset(new(std::nothrow) JoystickAuxState);if(!auxiliary)return {Error::out_of_memory};
            if(auto s=auxiliary->init(d.auxiliary,d.events,d.event_reserve);!s)return s;
        }
        if(!name_.assign({d.name.data(),d.name.size()})||!axes_.assign(d.axes)||!buttons_.reserve(d.buttons)||!hats_.reserve(d.hats)||(d.events&&!events_.reserve(d.event_reserve)))return {Error::out_of_memory};
        buttons_.clear();hats_.clear();events_.clear();consumed_=0;
        for(std::uint32_t i=0;i<d.buttons;++i)(void)buttons_.push({i,false});
        for(std::uint32_t i=0;i<d.hats;++i)(void)hats_.push(JoystickHat::centered);
        info_={static_cast<std::uint32_t>(d.axes.size()),d.buttons,d.vendor_id,d.product_id,d.hats,d.auxiliary.balls,static_cast<std::uint32_t>(d.auxiliary.fingers_per_touchpad.size()),static_cast<std::uint32_t>(d.auxiliary.sensors.size()),d.auxiliary.power};record_events_=d.events;output_=d.output;auxiliary_=std::move(auxiliary);packet_=0;++generation_;attached_=true;return {};
    }
    void detach() noexcept {attached_=false;events_.clear();consumed_=0;axes_.clear();buttons_.clear();hats_.clear();name_.clear();output_={};auxiliary_.reset();}
    [[nodiscard]] JoystickAuxState* auxiliary() noexcept{return attached_?auxiliary_.get():nullptr;}
    [[nodiscard]] const JoystickAuxState* auxiliary()const noexcept{return attached_?auxiliary_.get():nullptr;}
    [[nodiscard]] Status reserve_events(std::size_t n) noexcept{return events_.reserve(n)?Status{}:Status{Error::out_of_memory};}
    [[nodiscard]] Status set_axis(std::uint32_t index,std::int32_t value) noexcept {
        if(!attached_)return {Error::not_ready};if(index>=axes_.size())return {Error::invalid_argument};auto& a=axes_[index];if(value<a.minimum||value>a.maximum)return {Error::invalid_argument};if(a.value==value)return {};
        if(auto s=enqueue(VirtualSampleType::axis,a.code,value);!s)return s;a.value=value;++packet_;return {};
    }
    [[nodiscard]] Status set_button(std::uint32_t index,bool value) noexcept {
        if(!attached_)return {Error::not_ready};if(index>=buttons_.size())return {Error::invalid_argument};auto& b=buttons_[index];if(b.down==value)return {};
        if(auto s=enqueue(VirtualSampleType::button,b.code,value);!s)return s;b.down=value;++packet_;return {};
    }
    [[nodiscard]] Status set_hat(std::uint32_t index,JoystickHat value) noexcept {
        if(!attached_)return {Error::not_ready};if(index>=hats_.size())return {Error::invalid_argument};switch(value){case JoystickHat::centered:case JoystickHat::up:case JoystickHat::right:case JoystickHat::down:case JoystickHat::left:case JoystickHat::up_right:case JoystickHat::down_right:case JoystickHat::down_left:case JoystickHat::up_left:break;default:return {Error::invalid_argument};}if(hats_[index]==value)return {};
        if(auto s=enqueue(VirtualSampleType::hat,index,static_cast<std::int32_t>(value));!s)return s;hats_[index]=value;++packet_;return {};
    }
    [[nodiscard]] Result<JoystickInfo> info()const noexcept {if(!attached_)return std::unexpected(Status{Error::not_ready});return info_;}
    [[nodiscard]] Result<std::size_t> axes(std::span<JoystickAxis> out={})const noexcept{return copy_out(axes_.view(),out);}
    [[nodiscard]] Result<std::size_t> buttons(std::span<JoystickButton> out={})const noexcept{return copy_out(buttons_.view(),out);}
    [[nodiscard]] Result<std::size_t> hats(std::span<JoystickHat> out={})const noexcept{return copy_out(hats_.view(),out);}
    [[nodiscard]] std::span<const JoystickAxis> axis_view()const noexcept{return attached_?axes_.view():std::span<const JoystickAxis>{};}
    [[nodiscard]] std::span<const JoystickHat> hat_view()const noexcept{return attached_?hats_.view():std::span<const JoystickHat>{};}
    [[nodiscard]] std::span<const NativeButton> button_view()const noexcept{return attached_?buttons_.view():std::span<const NativeButton>{};}
    [[nodiscard]] Result<std::size_t> read(std::span<Joystick::Sample> out) noexcept {
        if(!attached_)return std::unexpected(Status{Error::not_ready});auto n=std::min(out.size(),events_.size()-consumed_);if(n)std::copy_n(events_.view().data()+consumed_,n,out.data());consumed_+=n;if(consumed_==events_.size()){events_.clear();consumed_=0;}return n;
    }
};
}
