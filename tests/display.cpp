#include <tpl/tpl.hpp>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);std::abort();}}while(false)
using namespace tpl;
void checksum(std::span<std::uint8_t,128> b){unsigned sum=0;for(unsigned i=0;i<127;++i)sum+=b[i];b[127]=static_cast<uint8_t>(-sum);}
int main(){
    std::array<std::uint8_t,256> data{};data[0]=0;for(unsigned i=1;i<7;++i)data[i]=255;data[18]=1;data[19]=4;data[20]=0xb0;data[21]=60;data[22]=34;data[126]=1;
    auto e=std::span<std::uint8_t,128>(data.data()+128,128);e[0]=2;e[1]=3;e[2]=15;e[4]=0xe6;e[5]=6;e[6]=12;e[7]=1;e[8]=128;e[9]=64;e[10]=64;e[11]=0xe3;e[12]=5;e[13]=0xe0;e[14]=0;
    checksum(std::span<std::uint8_t,128>(data.data(),128));checksum(e);
    auto d=parse_edid(data);CHECK(d);CHECK(d->hdr_supported==Support::yes&&d->hdr_pq==Support::yes&&d->hdr_hlg==Support::yes);CHECK(d->wide_color_supported==Support::yes);CHECK(d->hdr_active==Support::unknown&&d->vrr_supported==Support::unknown);CHECK(d->bits_per_component==10);CHECK(d->physical_width_mm==600);CHECK(d->max_luminance_nits==800.f);CHECK(d->max_full_frame_nits==200.f);CHECK(d->min_luminance_nits&&std::abs(*d->min_luminance_nits-0.50393f)<0.001f);
    for(unsigned n=0;n<256;++n)CHECK(!parse_edid(std::span<const uint8_t>(data.data(),n)));data[128]^=1;CHECK(!parse_edid(data));data[128]^=1;e[2]=5;checksum(e);CHECK(!parse_edid(data));
    Platform p;CHECK(!p.display_capabilities(1));CHECK(p.init({.backend=Backend::headless}));auto w=p.create();CHECK(w);CHECK(p.display_capabilities(0).error().code==Error::invalid_argument);CHECK(p.display_capabilities(1).error().code==Error::unsupported);CHECK(p.set_display_mode(1,{0,1080}).code==Error::invalid_argument);CHECK(p.set_display_mode(1,{1920,1080,32,NAN}).code==Error::invalid_argument);CHECK(p.set_display_mode(1,{1920,1080,32,60}).code==Error::unsupported);CHECK(p.set_display_hdr(1,true).code==Error::unsupported);CHECK(p.window_display(*w).error().code==Error::unsupported);CHECK(p.shutdown());
    static_assert(normalize_axis(50,0,100)==.5f);static_assert(normalize_axis(25,0,100,true)==.75f);static_assert(!normalize_axis(0,0,0));
    Input input{};input.keys[3]|=1ull<<32;CHECK(modifier(input,KeyModifier::control));input.x=123;CHECK(mouse_axis(input,MouseAxis::x)==123);CHECK(touch_phase(EventType::touch_cancel)==TouchPhase::cancel);
    Event pen{EventType::pen_move};pen.native=pack_pointer({32768,250,-120,true,true});CHECK(pen_axis(pen,PenAxis::tilt_x)==2.5f);CHECK(!pen_axis(pen,PenAxis::rotation));
#if TPL_GAMEPAD
    GamepadState pad{};CHECK(!pad.axis(GamepadAxis::left_x));pad.connected=true;pad.lx=32767;pad.lt=255;CHECK(pad.axis(GamepadAxis::left_x)==1.f);CHECK(pad.axis(GamepadAxis::left_trigger)==1.f);
#endif
#if TPL_JOYSTICK
    constexpr JoystickAxis raw[]{ {123,0,100,75} };static_assert(mapped_axis(std::span<const JoystickAxis>(raw),AxisBinding<WheelAxis>{WheelAxis::brake,123,true})==.25f);static_assert(!mapped_axis(std::span<const JoystickAxis>(raw),AxisBinding<WheelAxis>{WheelAxis::brake,456,false}));
#endif
#if TPL_DX12
    CHECK(!dx12::tearing_supported(nullptr));CHECK(dx12::set_color_space(nullptr,ColorSpace::rec2020_pq).code==Error::invalid_argument);
#endif
}
