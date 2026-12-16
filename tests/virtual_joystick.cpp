#include <tpl/tpl.hpp>
#include <cstdlib>
#include <cstdio>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);std::abort();}}while(false)
int main(){using namespace tpl;
 VirtualJoystick v;Joystick j;CHECK(!j.open(v));
 constexpr JoystickAxis desc[]={{44,-1000,1000,0},{95,0,1000,0}};
 CHECK(v.attach({desc,2048,2,123,456,true,4096}));CHECK(j.open(v));CHECK(j.info()->buttons==2048);CHECK(j.axes()==2);CHECK(j.buttons()==2048);
 CHECK(v.set_button(2047,true));CHECK(v.set_button(2047,true));CHECK(v.set_axis(0,1000));CHECK(v.set_axis(1,1000));CHECK(v.set_hat(1,JoystickHat::up_left));CHECK(!v.set_axis(1,1001));CHECK(!v.set_button(2048,true));CHECK(!v.set_hat(1,static_cast<JoystickHat>(15)));
 std::array<Joystick::Sample,2> out{};CHECK(j.read(out)==2);CHECK(out[0].code==2047&&out[0].value==1&&out[0].type==1);CHECK(out[1].code==44&&out[1].value==1000);
 CHECK(v.set_button(2047,false));CHECK(j.read(out)==2);CHECK(out[0].code==95&&out[1].type==static_cast<unsigned>(VirtualSampleType::hat));CHECK(j.read(out)==1&&out[0].code==2047&&out[0].value==0);CHECK(j.read(out)==0);
 CHECK(v.set_button(2047,true));
#if TPL_GAMEPAD
 constexpr ButtonBinding<GamepadButton> buttons[]={{GamepadButton::south,2047}};
 constexpr AxisBinding<GamepadAxis> axes[]={{GamepadAxis::left_x,44,true},{GamepadAxis::right_trigger,95,false}};
 auto mapping=PreparedGamepadMapping::prepare({buttons,axes},v.button_view(),v.axis_view());CHECK(mapping);auto state=mapping->read(v.button_view(),v.axis_view());CHECK(state&&state->down(GamepadButton::south)&&state->lx==-32768&&state->rt==255);
 CHECK(!mapping->read(v.button_view().first(4),v.axis_view()));
 constexpr ButtonBinding<GamepadButton> bad[]={{static_cast<GamepadButton>(3),0}};CHECK(!PreparedGamepadMapping::prepare({bad,{}},v.button_view(),v.axis_view()));
#endif
 std::array<JoystickButton,1> small{};CHECK(j.buttons(small).error().native==2048);v.detach();CHECK(!j.info());CHECK(j.close());CHECK(v.attach({desc,1,1,{},{},false,0}));CHECK(j.open(v));CHECK(v.set_button(0,true));CHECK(j.read(out)==0);CHECK(j.close());v.detach();
 Platform p;CHECK(p.init({.backend=Backend::headless}));auto w=p.create();CHECK(w);CHECK(metal::layer(p,*w).error().code==Error::unsupported);CHECK(!p.create({.graphics=GraphicsApi::metal}));CHECK(p.shutdown());
 std::puts("virtual joystick and runtime mapping tests passed");}
