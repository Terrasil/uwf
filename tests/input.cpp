#include <uwf/platform.hpp>
#include <uwf/image_cursor_animation.hpp>
#if UWF_HID
#include <uwf/hid.hpp>
#endif
#if UWF_GAMEPAD
#include <uwf/gamepad.hpp>
#endif
#include <cstdlib>
#define CHECK(x) do {if(!(x))std::abort();}while(false)
int main(){using namespace uwf;
 Platform p; CHECK(p.init({.backend=Backend::headless,.event_mode=EventMode::hybrid}));
 const auto w=p.create();CHECK(w);
 constexpr PointerAttributes attrs{12345,-4500,2100,true,true};
 constexpr auto sample_pointer=pointer_attributes({EventType::pen_move,1,0,0,0,1,pack_pointer(attrs)});
 static_assert(sample_pointer.pressure==12345&&sample_pointer.tilt_x==-4500&&sample_pointer.tilt_y==2100&&sample_pointer.has_tilt&&sample_pointer.has_pressure);
 static_assert(key_from_win32(1)==Key::escape && key_from_xcb(9)==Key::escape && key_from_cocoa(53)==Key::escape);
 static_assert(key_from_evdev(30)==Key::a && key_from_cocoa(0)==Key::a && key_from_win32(30)==Key::a);
 static_assert(key_from_win32(0x14b)==Key::left && key_from_evdev(105)==Key::left);
 std::array<uint32_t,4> pixels{};ImageView image{pixels,2,2};CHECK(p.set_icon(*w,image));CHECK(p.set_cursor(*w,SystemCursor::hand));CHECK(!p.set_cursor(*w,image,2,0));CHECK(p.flash(*w));CHECK(!p.size_limits(*w,{100,0,10,0}));CHECK(p.size_limits(*w,{10,10,100,100}));
 std::array<ImageCursorFrame,2> frames{{{image,10,0,0},{image,20,1,1}}};ImageCursorAnimation anim;CHECK(anim.init(frames));CHECK(anim.next_delay_ns(0)==10);CHECK(anim.next_delay_ns(10)==20);CHECK(anim.next_delay_ns(29)==1);CHECK(anim.next_delay_ns(10,false)==UINT64_MAX);CHECK(anim.update(p,*w,0));CHECK(anim.update(p,*w,11));CHECK(anim.update(p,*w,30));
#if UWF_HID
 HidDevice hid;std::array<std::byte,4> buf{};CHECK(hid.read(buf).error().code==Error::not_initialized);CHECK(!hid.open(""));CHECK(!hid.open("/definitely-not-a-hid-device"));CHECK(!hid.is_open());CHECK(!enumerate_hid(nullptr));
#if defined(__linux__) && !defined(__ANDROID__)
 CHECK(enumerate_hid([](void*,std::string_view) noexcept {return true;}));
#endif
#endif
 CHECK(p.inject({EventType::mouse_down,*w,1,17,29,0}));
 CHECK(p.inject({EventType::mouse_move,*w,2,99,100}));
 CHECK(p.inject({EventType::mouse_up,*w,3,101,102,0}));
 CHECK(p.events().size()==2);CHECK(p.events()[0].a==17&&p.events()[0].b==29);
 CHECK(p.events()[1].a==101&&p.events()[1].b==102);
 auto state=p.state_view(*w);CHECK(state);CHECK(!(*state)->input.button(MouseButton::left));CHECK((*state)->input.x==101);
 CHECK(p.inject({EventType::mouse_down,*w,4,0,0,2}));CHECK((*p.state_view(*w))->input.button(MouseButton::right));
 CHECK(p.update());CHECK(p.events().empty());CHECK((*p.state_view(*w))->input.button(MouseButton::right));
 CHECK(p.inject({EventType::focus_lost,*w}));CHECK(!(*p.state_view(*w))->input.button(MouseButton::right));
 CHECK(p.shutdown());
#if UWF_GAMEPAD
 constexpr GamepadState before{}, after{true,static_cast<std::uint16_t>(PadButton::a)};
 static_assert(after.down(PadButton::a)&&after.pressed(PadButton::a,before));
 static_assert(GamepadState::axis(-32768)==-1.f&&GamepadState::axis(32767)==1.f);
 static_assert(GamepadState{true}.released(PadButton::a,after));
Gamepads pads;GamepadState sample{true,static_cast<std::uint16_t>(PadButton::a)};
 CHECK(pads.init_provider(&sample,[](void*) noexcept -> std::uint32_t{return 1;},[](void* ctx,std::uint32_t) noexcept -> Result<GamepadState>{return *static_cast<GamepadState*>(ctx);}));
 CHECK(pads.count()==1);CHECK(pads.read(0)->down(PadButton::a));CHECK(!pads.read(1));CHECK(pads.rumble(0,1,1).code==Error::unsupported);pads.shutdown();
#if defined(__linux__) && !defined(__ANDROID__)
 CHECK(pads.init());CHECK(pads.refresh());pads.shutdown();
#endif
#endif
}
