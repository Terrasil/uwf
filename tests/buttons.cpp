#include <uwf/uwf.hpp>
#include <cstdlib>
#include <cstdio>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);std::abort();}}while(false)
int main(){using namespace uwf;
 static_assert(key_from_evdev(164)==Key::media_play_pause);
 static_assert(key_from_win32(0x122)==Key::media_play_pause);
 static_assert(key_from_evdev(122)==Key::language1);
 static_assert(key_from_evdev(183)==Key::f13);
 static_assert(static_cast<unsigned>(Key::keypad_hexadecimal)==221);
 static_assert(Input::key_capacity==static_cast<unsigned>(Key::keyboard_light_up)+1);
 static_assert(Input::key_capacity<512);
 static_assert(static_cast<unsigned>(MouseButton::button32)==31);
 constexpr NativeButton raw[]={{100000,true},{300,false},{400000,false}};
 using Map=ButtonMap<WheelButton,ButtonBinding<WheelButton>{WheelButton::gear1,100000},ButtonBinding<WheelButton>{WheelButton::gear1,300},ButtonBinding<WheelButton>{WheelButton::gear2,400000}>;
 static_assert(Map::active<WheelButton::gear1>(raw)==true);
 static_assert(Map::active<WheelButton::gear2>(raw)==false);
 static_assert(!Map::active<WheelButton::gear3>(raw).has_value());
 ButtonState held;CHECK(held.reserve(17));
 for(std::uint32_t i=0;i<2048;++i)CHECK(held.set({ButtonDomain::joystick,i*1000u},true));
 CHECK(held.held().size()==2048);CHECK(held.down({ButtonDomain::joystick,2047000}));CHECK(!held.down({ButtonDomain::wheel,2047000}));
 CHECK(held.set({ButtonDomain::joystick,2047000},true));CHECK(held.held().size()==2048);
 CHECK(held.set({ButtonDomain::joystick,2047000},false));CHECK(!held.down({ButtonDomain::joystick,2047000}));CHECK(held.held().size()==2047);
 CHECK(held.set({ButtonDomain::hid,UINT32_MAX},true));CHECK(held.down({ButtonDomain::hid,UINT32_MAX}));held.clear();
 Platform p;CHECK(p.init({.backend=Backend::headless,.event_mode=EventMode::events}));auto w=p.create();CHECK(w);auto second=p.create();CHECK(second);
 CHECK(p.inject({EventType::key_down,*w,0,0,0,0,0xF123}));
 CHECK(p.inject({EventType::key_down,*w,0,0,0,static_cast<unsigned>(Key::media_play_pause),164}));
 CHECK(p.inject({EventType::mouse_down,*w,0,0,0,90001}));
 CHECK(p.inject({EventType::mouse_down,*w,0,0,0,31}));
 CHECK(p.inject({EventType::focus_lost,*second}));
 for(auto e:p.events())CHECK(held.apply(*w,e));
 CHECK(held.down({ButtonDomain::native_key,0xF123}));CHECK(held.down(Key::media_play_pause));CHECK(held.down({ButtonDomain::mouse,90001}));CHECK(held.down(MouseButton::button32));
 auto v=p.state_view(*w);CHECK(v);CHECK((*v)->input.key(Key::media_play_pause));CHECK((*v)->input.button(MouseButton::button32));CHECK(!(*v)->input.button(90001));
 CHECK(p.update());CHECK(p.inject({EventType::key_up,*w,0,0,0,0,0xF123}));CHECK(p.inject({EventType::mouse_up,*w,0,0,0,90001}));for(auto e:p.events())CHECK(held.apply(*w,e));CHECK(!held.down({ButtonDomain::native_key,0xF123}));CHECK(!held.down({ButtonDomain::mouse,90001}));CHECK(held.down(MouseButton::button32));
 CHECK(p.update());CHECK(p.inject({EventType::focus_lost,*w}));for(auto e:p.events())CHECK(held.apply(*w,e));CHECK(held.held().empty());CHECK(p.shutdown());
#if UWF_GAMEPAD
 constexpr GamepadState pad{true,static_cast<std::uint32_t>(PadButton::paddle_right2)|static_cast<std::uint32_t>(PadButton::guide)};
 static_assert(pad.down(PadButton::paddle_right2)&&pad.down(PadButton::guide)&&!pad.down(PadButton::a));
 Gamepads g;CHECK(!g.raw_buttons(0));
#endif
 std::printf("Input sizeof=%zu, key slots=%zu, Gamepad semantic/raw mapping tests passed\n",sizeof(Input),Input::key_capacity);
}
