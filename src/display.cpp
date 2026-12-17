#include "native.hpp"
#include <cmath>
namespace uwf {
std::optional<DisplayCapabilities> parse_edid(std::span<const std::uint8_t> b) noexcept {
    constexpr std::array<std::uint8_t,8> header{0,255,255,255,255,255,255,0};
    if(b.size()<128||!std::equal(header.begin(),header.end(),b.begin())||b[18]!=1)return {};
    const auto blocks=std::size_t(b[126])+1;
    if(b.size()<blocks*128)return {};
    for(std::size_t n=0;n<blocks;++n){std::uint8_t sum=0;for(auto v:b.subspan(n*128,128))sum=static_cast<std::uint8_t>(sum+v);if(sum)return {};}
    DisplayCapabilities d{};
    if(b[21]&&b[22]){d.physical_width_mm=unsigned(b[21])*10;d.physical_height_mm=unsigned(b[22])*10;}
    if(b[19]>=4&&(b[20]&128)){auto depth=(b[20]>>4)&7;if(depth>=1&&depth<=6)d.bits_per_component=4+2*depth;}
    auto xy=[&](unsigned i,unsigned low,unsigned shift){return float((unsigned(b[i])<<2)|((unsigned(b[low])>>shift)&3))/1024.f;};
    ColorPrimaries c{{xy(27,25,6),xy(28,25,4)},{xy(29,25,2),xy(30,25,0)},{xy(31,26,6),xy(32,26,4)},{xy(33,26,2),xy(34,26,0)}};
    if(c.red.x>0&&c.green.y>0&&c.blue.x>0&&c.white.y>0)d.primaries=c;
    for(std::size_t n=1;n<blocks;++n){auto ext=b.subspan(n*128,128);if(ext[0]!=2||ext[1]<3)continue;
        const unsigned end=ext[2];if(end==0)continue;if(end<4||end>127)return {};
        for(unsigned i=4;i<end;){auto tag=ext[i]>>5;unsigned len=ext[i]&31;++i;if(i+len>end)return {};auto p=ext.subspan(i,len);i+=len;
            if(tag!=7||p.empty())continue;
            if(p[0]==6&&p.size()>=3){ // CTA HDR static metadata data block
                if(p[1]&4)d.hdr_pq=Support::yes;else if(d.hdr_pq==Support::unknown)d.hdr_pq=Support::no;
                if(p[1]&8)d.hdr_hlg=Support::yes;else if(d.hdr_hlg==Support::unknown)d.hdr_hlg=Support::no;
                if(p[1]&14)d.hdr_supported=Support::yes;
                if(p[2]&1)d.hdr_static_metadata=Support::yes;else if(d.hdr_static_metadata==Support::unknown)d.hdr_static_metadata=Support::no;
                if(p.size()>3&&p[3])d.max_luminance_nits=50.f*std::exp2(float(p[3])/32.f);
                if(p.size()>4&&p[4])d.max_full_frame_nits=50.f*std::exp2(float(p[4])/32.f);
                if(p.size()>5&&p[5]&&d.max_luminance_nits){float v=float(p[5])/255.f;d.min_luminance_nits=*d.max_luminance_nits*v*v/100.f;}
            }
            if(p[0]==5&&p.size()>=3&&(p[1]&0xe0))d.wide_color_supported=Support::yes; // BT.2020 colorimetry
        }
    }
    return d;
}
Result<DisplayCapabilities> Platform::display_capabilities(std::uintptr_t id) noexcept {
    if(auto s=check();!s)return std::unexpected(s);if(!id)return std::unexpected(Status{Error::invalid_argument});
    if(backend_==Backend::headless)return std::unexpected(Status{Error::unsupported});return detail::NativeOps::display_caps(*this,id);
}
Status Platform::set_display_mode(std::uintptr_t id,const DisplayMode& mode) noexcept {
    if(auto s=check();!s)return s;if(!id||!mode.width||!mode.height||!std::isfinite(mode.refresh_hz)||mode.refresh_hz<0)return {Error::invalid_argument};
    if(backend_==Backend::headless)return {Error::unsupported};return detail::NativeOps::change_mode(*this,id,mode);
}
Status Platform::set_display_hdr(std::uintptr_t id,bool enabled) noexcept {
    if(auto s=check();!s)return s;if(!id)return {Error::invalid_argument};if(backend_==Backend::headless)return {Error::unsupported};return detail::NativeOps::change_hdr(*this,id,enabled);
}
Result<std::uintptr_t> Platform::window_display(Window w) noexcept {
    auto m=metrics(w);if(!m)return std::unexpected(m.error());
    if(backend_==Backend::wayland||backend_==Backend::android||backend_==Backend::uikit||backend_==Backend::headless)return std::unexpected(Status{Error::unsupported});
    struct C {Rect r;std::uintptr_t id{};std::uint64_t best{};};C c{m->frame};
    auto status=displays([](void* p,const DisplayInfo& d) noexcept {auto& c=*static_cast<C*>(p);const auto& a=c.r;const auto& b=d.bounds;
        const auto x=std::max<std::int64_t>(0,std::min(std::int64_t(a.x)+a.width,std::int64_t(b.x)+b.width)-std::max(a.x,b.x));
        const auto y=std::max<std::int64_t>(0,std::min(std::int64_t(a.y)+a.height,std::int64_t(b.y)+b.height)-std::max(a.y,b.y));
        auto area=std::uint64_t(x)*std::uint64_t(y);if(area>c.best){c.best=area;c.id=d.id;}return true;},&c);
    if(!status)return std::unexpected(status);if(!c.id)return std::unexpected(Status{Error::not_ready});return c.id;
}
Status Platform::center_window(Window w,std::uintptr_t id) noexcept {
    auto m=metrics(w);if(!m)return m.error();if(!id){auto d=window_display(w);if(!d)return d.error();id=*d;}
    if(backend_!=Backend::win32&&backend_!=Backend::cocoa&&backend_!=Backend::xcb)return {Error::unsupported};
    struct C {std::uintptr_t id;Rect area{};bool found{};};C c{id};
    auto s=displays([](void* p,const DisplayInfo& d) noexcept {auto& c=*static_cast<C*>(p);if(d.id!=c.id)return true;c.area=d.work_area.width&&d.work_area.height?d.work_area:d.bounds;c.found=true;return false;},&c);
    if(!s)return s;if(!c.found)return {Error::invalid_argument};
    auto x=std::int64_t(c.area.x)+(std::int64_t(c.area.width)-m->frame.width)/2;
    auto y=std::int64_t(c.area.y)+(std::int64_t(c.area.height)-m->frame.height)/2;
    if(x<INT32_MIN||x>INT32_MAX||y<INT32_MIN||y>INT32_MAX)return {Error::invalid_argument};
    return window_action(w,WindowAction::move,static_cast<int>(x),static_cast<int>(y));
}
}
