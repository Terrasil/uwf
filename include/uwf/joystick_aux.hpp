#pragma once
#include <uwf/input_types.hpp>
#include <cmath>
#include <cstring>
namespace uwf {
enum class DevicePowerState : std::uint8_t {unknown,wired,discharging,charging,charged};
struct DevicePower {DevicePowerState state{};std::optional<std::uint8_t> percent{};constexpr bool operator==(const DevicePower&)const noexcept=default;};
struct JoystickBall {std::int64_t dx{},dy{};};
struct JoystickFinger {float x{},y{},pressure{};bool down{};constexpr bool operator==(const JoystickFinger&)const noexcept=default;};
struct JoystickSensorDesc {SensorType type{};float nominal_hz{};};
struct JoystickSensor {JoystickSensorDesc desc{};std::array<float,3> values{};std::uint64_t time_ns{};bool valid{};};
struct VirtualAuxDesc {
    std::uint32_t balls{};
    std::span<const std::uint32_t> fingers_per_touchpad{};
    std::span<const JoystickSensorDesc> sensors{};
    bool power{};
};
enum class JoystickAuxEventType : std::uint8_t {ball,touch,sensor,power};
struct JoystickAuxEvent {
    JoystickAuxEventType type{};std::uint32_t index{},finger{};
    JoystickBall ball{};JoystickFinger touch{};JoystickSensor sensor{};DevicePower power{};
};
class VirtualJoystick;
// Optional state allocated only if auxiliary capabilities were requested.
// A single owner; events have their own queue, separate from scalar button/axis events.
class JoystickAuxState {
    friend class VirtualJoystick;
    detail::Buffer<JoystickBall,0> balls_;
    detail::Buffer<JoystickFinger,0> fingers_;
    detail::Buffer<std::size_t,0> offsets_;
    detail::Buffer<JoystickSensor,0> sensors_;
    detail::Buffer<JoystickAuxEvent,0> queue_;
    std::size_t consumed_{};
    bool record_{},has_power_{};
    DevicePower power_{};
    static constexpr std::int64_t sat(std::int64_t a,std::int64_t b)noexcept {
        if(b>0&&a>INT64_MAX-b)return INT64_MAX;if(b<0&&a<INT64_MIN-b)return INT64_MIN;return a+b;
    }
    [[nodiscard]] Status enqueue(JoystickAuxEvent e)noexcept {
        if(!record_)return {};
        if(consumed_==queue_.size()){queue_.clear();consumed_=0;}
        else if(consumed_>=queue_.size()-consumed_){
            auto live=queue_.view().subspan(consumed_);
            std::memmove(queue_.view().data(),live.data(),live.size_bytes());queue_.truncate(live.size());consumed_=0;
        }
        return queue_.push(e)?Status{}:Status{Error::out_of_memory};
    }
    [[nodiscard]] Status init(VirtualAuxDesc d,bool record,std::size_t event_reserve)noexcept {
        if(d.sensors.size()>UINT32_MAX||d.fingers_per_touchpad.size()>UINT32_MAX||d.fingers_per_touchpad.size()==SIZE_MAX)return {Error::invalid_argument};
        std::size_t total=0;
        for(auto n:d.fingers_per_touchpad){if(!n||n>SIZE_MAX-total)return {Error::invalid_argument};total+=n;}
        for(auto s:d.sensors)if(s.type>SensorType::ambient_light||!std::isfinite(s.nominal_hz)||s.nominal_hz<0)return {Error::invalid_argument};
        if(!balls_.reserve(d.balls)||!offsets_.reserve(d.fingers_per_touchpad.size()+1)||!fingers_.reserve(total)||!sensors_.reserve(d.sensors.size())||(record&&!queue_.reserve(event_reserve)))return {Error::out_of_memory};
        record_=record;has_power_=d.power;
        for(std::uint32_t i=0;i<d.balls;++i)(void)balls_.push({});
        (void)offsets_.push(0);total=0;for(auto n:d.fingers_per_touchpad){total+=n;(void)offsets_.push(total);}
        for(std::size_t i=0;i<total;++i)(void)fingers_.push({});
        for(auto s:d.sensors)(void)sensors_.push({s});
        return {};
    }
    [[nodiscard]] Result<std::size_t> finger_index(std::uint32_t pad,std::uint32_t finger)const noexcept{
        auto o=offsets_.view();if(o.empty()||pad>=o.size()-1||finger>=o[pad+1]-o[pad])return std::unexpected(Status{Error::invalid_argument});
        return o[pad]+finger;
    }
public:
    [[nodiscard]] std::uint32_t ball_count()const noexcept{return static_cast<std::uint32_t>(balls_.size());}
    [[nodiscard]] std::uint32_t touchpad_count()const noexcept{return offsets_.size()?static_cast<std::uint32_t>(offsets_.size()-1):0;}
    [[nodiscard]] std::uint32_t sensor_count()const noexcept{return static_cast<std::uint32_t>(sensors_.size());}
    [[nodiscard]] Result<std::uint32_t> finger_count(std::uint32_t p)const noexcept{auto o=offsets_.view();if(o.empty()||p>=o.size()-1)return std::unexpected(Status{Error::invalid_argument});return static_cast<std::uint32_t>(o[p+1]-o[p]);}
    [[nodiscard]] Result<JoystickFinger> touch(std::uint32_t p,std::uint32_t f)const noexcept{auto i=finger_index(p,f);if(!i)return std::unexpected(i.error());return fingers_.view()[*i];}
    [[nodiscard]] Result<JoystickSensor> sensor(std::uint32_t i)const noexcept{if(i>=sensors_.size())return std::unexpected(Status{Error::invalid_argument});return sensors_.view()[i];}
    [[nodiscard]] Result<DevicePower> power()const noexcept{if(!has_power_)return std::unexpected(Status{Error::unsupported});return power_;}
    [[nodiscard]] Result<JoystickBall> take_ball(std::uint32_t i)noexcept{if(i>=balls_.size())return std::unexpected(Status{Error::invalid_argument});return std::exchange(balls_[i],{});}
    [[nodiscard]] Status add_ball(std::uint32_t i,std::int64_t dx,std::int64_t dy)noexcept{
        if(i>=balls_.size())return {Error::invalid_argument};if(!dx&&!dy)return {};
        JoystickAuxEvent e{JoystickAuxEventType::ball,i};e.ball={dx,dy};if(auto s=enqueue(e);!s)return s;
        auto& b=balls_[i];b.dx=sat(b.dx,dx);b.dy=sat(b.dy,dy);return {};
    }
    [[nodiscard]] Status set_touch(std::uint32_t p,std::uint32_t f,JoystickFinger value)noexcept{
        auto i=finger_index(p,f);if(!i)return i.error();auto norm=[](float v){return std::isfinite(v)&&v>=0&&v<=1;};
        if(!norm(value.x)||!norm(value.y)||!norm(value.pressure))return {Error::invalid_argument};
        if(fingers_[*i]==value)return {};JoystickAuxEvent e{JoystickAuxEventType::touch,p,f};e.touch=value;if(auto s=enqueue(e);!s)return s;fingers_[*i]=value;return {};
    }
    [[nodiscard]] Status set_sensor(std::uint32_t i,std::array<float,3> value,std::uint64_t time_ns)noexcept{
        if(i>=sensors_.size()||!std::isfinite(value[0])||!std::isfinite(value[1])||!std::isfinite(value[2]))return {Error::invalid_argument};
        auto s=sensors_[i];if(s.valid&&time_ns<s.time_ns)return {Error::invalid_argument};s.values=value;s.time_ns=time_ns;s.valid=true;
        JoystickAuxEvent e{JoystickAuxEventType::sensor,i};e.sensor=s;if(auto r=enqueue(e);!r)return r;sensors_[i]=s;return {};
    }
    [[nodiscard]] Status set_power(DevicePower value)noexcept{
        if(!has_power_)return {Error::unsupported};
        if(value.state>DevicePowerState::charged||(value.percent&&*value.percent>100))return {Error::invalid_argument};
        if(power_==value)return {};JoystickAuxEvent e{JoystickAuxEventType::power};e.power=value;if(auto s=enqueue(e);!s)return s;power_=value;return {};
    }
    [[nodiscard]] Status reserve_events(std::size_t n)noexcept{return queue_.reserve(n)?Status{}:Status{Error::out_of_memory};}
    [[nodiscard]] std::size_t read(std::span<JoystickAuxEvent> out)noexcept{
        auto n=std::min(out.size(),queue_.size()-consumed_);if(n)std::copy_n(queue_.view().data()+consumed_,n,out.data());consumed_+=n;
        if(consumed_==queue_.size()){queue_.clear();consumed_=0;}return n;
    }
};
}
