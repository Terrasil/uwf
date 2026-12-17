#include <uwf/uwf.hpp>
#include <cstdio>
#include <cstdlib>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);std::abort();}}while(false)
int main(){
    using namespace uwf;
    VirtualJoystick source,other;VirtualJoystickRegistry registry;Joystick j;
    unsigned rumble=0;
    CHECK(source.attach({.axes=std::span<const JoystickAxis>{},.buttons=4097,.hats=3,.name="Test controller",.output={.context=&rumble,.rumble=[](void* p,std::uint16_t l,std::uint16_t h,std::uint32_t d)noexcept->Status{*static_cast<unsigned*>(p)=unsigned(l)+h+d;return {};}}}));
    CHECK(other.attach({.name="Second"}));
    auto id=registry.add(source), second=registry.add(other);CHECK(id&&second&&*id!=*second);CHECK(!registry.add(source));CHECK(registry.open(*id,j));
    CHECK(j.info()->hats==3);CHECK(j.hats()==3);CHECK(source.set_hat(2,JoystickHat::up_right));CHECK(source.packet()==1);
    std::array<JoystickHat,3> hats{};CHECK(j.hats(hats)==3&&hats[2]==JoystickHat::up_right);
    std::array<char,32> name{};auto n=j.name(name);CHECK(n&&std::string_view(name.data(),*n)=="Test controller");
    CHECK(source.rumble(1,2,3)&&rumble==6);CHECK(!source.set_led({1,2,3}));
    unsigned visits=0;CHECK(registry.enumerate([](void* ptr,const VirtualDeviceInfo&)noexcept{++*static_cast<unsigned*>(ptr);return true;},&visits));CHECK(visits==2);
#if UWF_GAMEPAD
    CHECK(source.set_button(4096,true));constexpr ButtonBinding<GamepadButton> binds[]={{GamepadButton::south,4096}};
    auto m=PreparedGamepadMapping::prepare({binds,{}},source.button_view(),source.axis_view());CHECK(m);auto s=registry.read(*id,*m);CHECK(s&&s->packet==2&&s->down(GamepadButton::south));
    constexpr GamepadHatBinding hb[]={{GamepadButton::up,2,JoystickHat::up},{GamepadButton::right,2,JoystickHat::right}};
    constexpr JoystickAxis ax[]={{98,-100,100,66}};
    constexpr GamepadAxisButtonBinding ab[]={{GamepadButton::left_trigger_button,98,50,true}};
    auto mapped=PreparedGamepadMapping::prepare({{}, {},hb,ab},{},ax,3);CHECK(mapped);
    auto state=mapped->read({},ax,0,hats);CHECK(state&&state->down(GamepadButton::up)&&state->down(GamepadButton::right)&&state->down(GamepadButton::left_trigger_button));
    CHECK(!mapped->read({},ax));
#endif
    source.detach();CHECK(!j.info());CHECK(source.attach({.name="Replacement"}));CHECK(!j.info()&&!registry.find(*id));CHECK(j.close());CHECK(registry.remove(*id));auto third=registry.add(source);CHECK(third&&*third>*second);CHECK(registry.remove(*third));CHECK(registry.remove(*second));
}
