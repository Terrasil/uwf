#pragma once
#include "native.hpp"
#include <xcb/xcb.h>
#include <xcb/xcbext.h>
#include <sys/uio.h>
#include <cstdlib>
#include <bit>
#include <cstring>
#if __has_include(<X11/extensions/XI2proto.h>)
#include <X11/extensions/XI2proto.h>
namespace uwf::detail {
struct XcbRaw {
    struct Axes {std::uint16_t device{};std::int32_t x=-1,y=-1;std::int64_t residual_x{},residual_y{};};
    Buffer<Axes,8> axes;
    xcb_atom_t rel_x{},rel_y{};std::uint8_t opcode{};Window focused{};
    static inline xcb_extension_t extension{"XInputExtension",0};
    template<class Q> static unsigned send(xcb_connection_t* c,Q& q,std::uint8_t opcode,bool is_void) noexcept {iovec v[4]{};v[2]={&q,sizeof(q)};v[3]={nullptr,(-sizeof(q))&3u};xcb_protocol_request_t req{2,&extension,opcode,static_cast<std::uint8_t>(is_void)};return xcb_send_request(c,XCB_REQUEST_CHECKED,v+2,&req);}
    static Status check(xcb_connection_t* c,unsigned seq) noexcept {auto* e=xcb_request_check(c,{seq});if(!e)return {};Status s{Error::native_failure,e->error_code};std::free(e);return s;}
    static xcb_atom_t atom(xcb_connection_t* c,const char* name) noexcept {auto* r=xcb_intern_atom_reply(c,xcb_intern_atom(c,1,static_cast<std::uint16_t>(std::strlen(name)),name),nullptr);if(!r)return 0;auto a=r->atom;std::free(r);return a;}
    Status init(xcb_connection_t* c,xcb_window_t root,const Config& cfg) noexcept {
        auto* ext=xcb_get_extension_data(c,&extension);if(!ext||!ext->present)return {Error::unsupported};opcode=ext->major_opcode;
        xXIQueryVersionReq query{};query.major_version=2;query.minor_version=1;
        auto* version=static_cast<xXIQueryVersionReply*>(xcb_wait_for_reply(c,send(c,query,X_XIQueryVersion,false),nullptr));if(!version)return {Error::unsupported};bool supported=version->major_version>2||(version->major_version==2&&version->minor_version>=1);std::free(version);if(!supported)return {Error::unsupported};
        struct Selection {xXISelectEventsReq q; xXIEventMask master;std::uint32_t raw; xXIEventMask all;std::uint32_t changes;};static_assert(sizeof(Selection)==28);
        Selection selection{};selection.q.win=root;selection.q.num_masks=2;selection.master={XIAllMasterDevices,1};selection.all={XIAllDevices,1};
        if(cfg.raw_mouse)selection.raw|=XI_RawMotionMask|XI_RawButtonPressMask|XI_RawButtonReleaseMask;
        if(cfg.raw_keyboard)selection.raw|=XI_RawKeyPressMask|XI_RawKeyReleaseMask;
        selection.changes=XI_HierarchyChangedMask|XI_DeviceChangedMask;
        auto s=check(c,send(c,selection,X_XISelectEvents,true));if(!s)return s;
        if(cfg.raw_mouse){rel_x=atom(c,"Rel X");rel_y=atom(c,"Rel Y");}return {};
    }
    Axes* find_axes(xcb_connection_t* c,std::uint16_t device) noexcept {
        for(auto& a:axes.view())if(a.device==device)return &a;
        xXIQueryDeviceReq q{};q.deviceid=device;
        auto* reply=static_cast<xXIQueryDeviceReply*>(xcb_wait_for_reply(c,send(c,q,X_XIQueryDevice,false),nullptr));if(!reply)return nullptr;
        Axes a{};a.device=device;auto* cur=reinterpret_cast<const std::byte*>(reply+1);std::size_t left=static_cast<std::size_t>(reply->length)*4;
        for(unsigned i=0;i<reply->num_devices&&left>=sizeof(xXIDeviceInfo);++i){xXIDeviceInfo info{};std::memcpy(&info,cur,sizeof(info));cur+=sizeof(info);left-=sizeof(info);auto name_bytes=(static_cast<std::size_t>(info.name_len)+3)&~std::size_t(3);if(name_bytes>left)break;cur+=name_bytes;left-=name_bytes;
            for(unsigned k=0;k<info.num_classes&&left>=sizeof(xXIAnyInfo);++k){xXIAnyInfo cls{};std::memcpy(&cls,cur,sizeof(cls));auto n=static_cast<std::size_t>(cls.length)*4;if(n<sizeof(cls)||n>left){left=0;break;}if(cls.type==XIValuatorClass&&n>=sizeof(xXIValuatorInfo)){xXIValuatorInfo v{};std::memcpy(&v,cur,sizeof(v));if(v.mode==XIModeRelative){if(rel_x&&v.label==rel_x)a.x=v.number;if(rel_y&&v.label==rel_y)a.y=v.number;}}cur+=n;left-=n;}}
        std::free(reply);return axes.push(a)?&axes[axes.size()-1]:nullptr;
    }
    static std::int32_t whole(FP3232 raw,std::int64_t& residual) noexcept {
        // Accumulate fractions without overflowing signed 64-bit fixed-point arithmetic.
        const auto fraction=static_cast<std::int64_t>(raw.frac)+residual;auto integer=static_cast<std::int64_t>(raw.integral)+fraction/INT64_C(4294967296);
        residual=fraction%INT64_C(4294967296);if(integer<0&&residual>0){++integer;residual-=INT64_C(4294967296);}else if(integer>0&&residual<0){--integer;residual+=INT64_C(4294967296);}return static_cast<std::int32_t>(std::clamp<std::int64_t>(integer,INT32_MIN,INT32_MAX));
    }
    void event(Platform& p,xcb_connection_t* c,const xcb_generic_event_t* ev) noexcept {
        auto* ge=reinterpret_cast<const xcb_ge_generic_event_t*>(ev);if(ge->extension!=opcode)return;auto type=ge->event_type;
        if(type==XI_HierarchyChanged||type==XI_DeviceChanged){axes.clear();if(focused)NativeOps::event(p,{EventType::device_changed,focused});return;}
        if(!focused)return;const auto& cfg=NativeOps::config(p);auto* raw=reinterpret_cast<const xXIRawEvent*>(ev);auto source=raw->sourceid?raw->sourceid:raw->deviceid;
        RawSample sample{};sample.device=source;sample.flags=raw->flags;
        if(type==XI_RawKeyPress||type==XI_RawKeyRelease){if(cfg.raw_keyboard&&cfg.raw_handler){sample.kind=RawKind::keyboard;sample.control=RawControl::key;sample.native_code=raw->detail;sample.released=type==XI_RawKeyRelease;sample.code=static_cast<std::uint32_t>(key_from_xcb(raw->detail));cfg.raw_handler(cfg.raw_context,focused,sample);}return;}
        if(type==XI_RawButtonPress||type==XI_RawButtonRelease){if(cfg.raw_mouse&&cfg.raw_handler){sample.kind=RawKind::mouse;sample.control=RawControl::button;sample.released=type==XI_RawButtonRelease;sample.native_code=raw->detail;sample.code=raw->detail<=3&&raw->detail?raw->detail-1:raw->detail>=8?raw->detail-5:UINT32_MAX;cfg.raw_handler(cfg.raw_context,focused,sample);}return;}
        if(type!=XI_RawMotion||!cfg.raw_mouse)return;sample.control=RawControl::motion;
        auto* a=find_axes(c,source);if(!a||(a->x<0&&a->y<0))return;
        static_assert(sizeof(xXIRawEvent)==32);static_assert(sizeof(xcb_ge_generic_event_t)==36);
        auto* mask=reinterpret_cast<const std::uint8_t*>(ev)+sizeof(xcb_ge_generic_event_t);auto total=static_cast<std::uint64_t>(raw->length)*4;auto mask_bytes=static_cast<std::uint64_t>(raw->valuators_len)*4;if(mask_bytes>total)return;
        unsigned count=0;for(std::size_t i=0;i<mask_bytes;++i)count+=std::popcount(static_cast<unsigned>(mask[i]));auto vals_bytes=static_cast<std::uint64_t>(count)*sizeof(FP3232);if(mask_bytes+vals_bytes*2>total)return;
        auto* values=mask+mask_bytes+vals_bytes;unsigned index=0;
        for(std::size_t i=0;i<mask_bytes;++i){auto bits=static_cast<unsigned>(mask[i]);while(bits){auto bit=std::countr_zero(bits);auto code=static_cast<std::int32_t>(i*8+bit);if(code==a->x||code==a->y){FP3232 v{};std::memcpy(&v,values+index*sizeof(v),sizeof(v));if(code==a->x)sample.x=whole(v,a->residual_x);else sample.y=whole(v,a->residual_y);}bits&=bits-1;++index;}}
        if(cfg.raw_handler)cfg.raw_handler(cfg.raw_context,focused,sample);if(sample.x||sample.y)NativeOps::event(p,{EventType::raw_mouse,focused,0,sample.x,sample.y,0,source});
    }
};
}
#endif
