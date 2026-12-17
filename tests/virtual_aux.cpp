#include <uwf/uwf.hpp>
#include <cstdio>
#include <cstdlib>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);std::abort();}}while(false)
int main(){
    using namespace uwf;
    VirtualJoystick source;Joystick j;
    constexpr std::uint32_t fingers[]={2,4,50};
    constexpr JoystickSensorDesc sensors[]={{SensorType::accelerometer,100},{SensorType::gyroscope,200}};
    constexpr JoystickAxis axes[]={{10,-100,100,0}};
    unsigned rumble=0;
    CHECK(source.attach({.axes=axes,.buttons=2048,.hats=1,.name="Virtual",.output={.context=&rumble,.rumble=[](void* p,std::uint16_t l,std::uint16_t h,std::uint32_t)noexcept->Status{*static_cast<unsigned*>(p)=unsigned(l)+h;return {};}},
        .auxiliary={.balls=2,.fingers_per_touchpad=fingers,.sensors=sensors,.power=true}}));
    CHECK(j.open(source));auto info=j.info();CHECK(info&&info->balls==2&&info->touchpads==3&&info->sensors==2&&info->power);
    auto* a=source.auxiliary();CHECK(a&&a->finger_count(2)==50&&a->sensor_count()==2);
    CHECK(a->add_ball(0,INT64_MAX,INT64_MIN));CHECK(a->add_ball(0,4,-1));auto b=j.take_ball(0);CHECK(b&&b->dx==INT64_MAX&&b->dy==INT64_MIN);CHECK(j.take_ball(0)->dx==0);
    CHECK(a->set_touch(2,49,{0.25f,0.75f,1.f,true}));CHECK(!a->set_touch(2,50,{}));CHECK(!a->set_touch(0,0,{NAN,0,0,false}));
    CHECK(a->set_sensor(0,{1,2,3},12));CHECK(!a->set_sensor(0,{1,2,3},11));CHECK(a->set_power({DevicePowerState::charging,75}));CHECK(!a->set_power({DevicePowerState::charging,101}));
    auto v=j.auxiliary();CHECK(v&&(*v)->touch(2,49)->down&&(*v)->sensor(0)->values[2]==3&&(*v)->power()->percent==75);
    std::array<JoystickAuxEvent,2> events{};CHECK(j.read_auxiliary(events)==2&&events[0].type==JoystickAuxEventType::ball);CHECK(j.read_auxiliary(events)==2&&events[0].type==JoystickAuxEventType::touch);
    CHECK(j.read_auxiliary(events)==1&&events[0].type==JoystickAuxEventType::power);
#if UWF_GAMEPAD
    VirtualJoystickRegistry registry;auto id=registry.add(source);CHECK(id);
    VirtualGamepads adapter(registry);Gamepads gamepads;
    constexpr ButtonBinding<GamepadButton> binds[]={{GamepadButton::south,2047}};
    auto slot=adapter.add(*id,{binds,{}});CHECK(slot==0);CHECK(adapter.bind(gamepads));CHECK(gamepads.count()==1);
    CHECK(source.set_button(2047,true));CHECK(gamepads.read(*slot)->down(PadButton::south));CHECK(gamepads.raw_buttons(*slot)==2048);
    CHECK(gamepads.rumble(*slot,3,7)&&rumble==10);
    source.detach();CHECK(gamepads.read(*slot)&&!gamepads.read(*slot)->connected);CHECK(!gamepads.raw_buttons(*slot));CHECK(!j.auxiliary()&&!j.read({}));
    CHECK(adapter.remove(*slot));gamepads.shutdown();CHECK(registry.remove(*id));
#else
    source.detach();
#endif
    CHECK(j.close());CHECK(source.attach({}));CHECK(!source.auxiliary());
}
