#include <uwf/platform.hpp>
#include <xcb/xcb.h>
#if __has_include(<X11/extensions/randrproto.h>)
#include <xcb/xcbext.h>
#include <X11/extensions/randrproto.h>
#include <sys/uio.h>
#include <cstdlib>
#include <memory>
#endif
namespace uwf::detail {
#if __has_include(<X11/extensions/randrproto.h>)
namespace {
xcb_extension_t extension{"RANDR",0};
struct Free {void operator()(void* p)const noexcept{std::free(p);}};
template<class R>using Reply=std::unique_ptr<R,Free>;
template<class R,class Q> Reply<R> request(xcb_connection_t* c,unsigned char op,Q q) noexcept {
    iovec iov[4]{};iov[2]={&q,sizeof(q)};iov[3]={nullptr,(-sizeof(q))&3u};xcb_protocol_request_t proto{2,&extension,op,0};
    const auto seq=xcb_send_request(c,XCB_REQUEST_CHECKED,iov+2,&proto);xcb_generic_error_t* error=nullptr;
    auto* p=xcb_wait_for_reply(c,seq,&error);std::free(error);return Reply<R>(static_cast<R*>(p));
}
std::uint64_t total(std::uint32_t length) noexcept{return 32+std::uint64_t(length)*4;}
struct Resources {
    Reply<xRRGetScreenResourcesReply> r;
    const std::uint32_t* outputs{};const xRRModeInfo* modes{};
    bool init(xcb_connection_t* c,xcb_window_t root) noexcept {
        xRRQueryVersionReq ver{};ver.majorVersion=1;ver.minorVersion=3;auto v=request<xRRQueryVersionReply>(c,X_RRQueryVersion,ver);
        if(!v||v->majorVersion<1||(v->majorVersion==1&&v->minorVersion<3))return false;
        xRRGetScreenResourcesReq q{};q.window=root;r=request<xRRGetScreenResourcesReply>(c,X_RRGetScreenResourcesCurrent,q);
        if(!r)return false;const auto bytes=32ull+4ull*(r->nCrtcs+r->nOutputs)+32ull*r->nModes+r->nbytesNames;
        if(bytes>total(r->length))return false;
        outputs=reinterpret_cast<const std::uint32_t*>(r.get()+1)+r->nCrtcs;
        modes=reinterpret_cast<const xRRModeInfo*>(outputs+r->nOutputs);return true;
    }
    const xRRModeInfo* mode(std::uint32_t id)const noexcept{for(unsigned i=0;i<r->nModes;++i)if(modes[i].id==id)return modes+i;return nullptr;}
    Reply<xRRGetOutputInfoReply> output(xcb_connection_t* c,std::uint32_t id)const noexcept {
        xRRGetOutputInfoReq q{};q.output=id;q.configTimestamp=r->configTimestamp;auto out=request<xRRGetOutputInfoReply>(c,X_RRGetOutputInfo,q);
        if(!out||out->status||36ull+4ull*(out->nCrtcs+out->nModes+out->nClones)+out->nameLength>total(out->length))return {};return out;
    }
};
float refresh(const xRRModeInfo& m) noexcept {if(!m.hTotal||!m.vTotal)return 0;double v=double(m.dotClock)/(double(m.hTotal)*m.vTotal);if(m.modeFlags&RR_Interlace)v*=2;if(m.modeFlags&RR_DoubleScan)v*=0.5;return static_cast<float>(v);}
}
#endif
Status randr_displays(xcb_connection_t* c,xcb_screen_t* screen,DisplayVisitor cb,void* context) noexcept {
#if __has_include(<X11/extensions/randrproto.h>)
    Resources resources;if(!resources.init(c,screen->root))return {Error::unsupported};
    xRRGetOutputPrimaryReq q{};q.window=screen->root;auto primary=request<xRRGetOutputPrimaryReply>(c,X_RRGetOutputPrimary,q);unsigned count=0;
    for(unsigned i=0;i<resources.r->nOutputs;++i){auto id=resources.outputs[i];auto output=resources.output(c,id);if(!output||output->connection!=RR_Connected||!output->crtc)continue;
        xRRGetCrtcInfoReq cq{};cq.crtc=output->crtc;cq.configTimestamp=resources.r->configTimestamp;auto crtc=request<xRRGetCrtcInfoReply>(c,X_RRGetCrtcInfo,cq);if(!crtc||crtc->status||!crtc->width||!crtc->height)continue;
        DisplayInfo d{};d.id=id;d.bounds={crtc->x,crtc->y,crtc->width,crtc->height};d.pixel_width=crtc->width;d.pixel_height=crtc->height;d.primary=primary&&primary->output==id;d.name={reinterpret_cast<const char*>(output.get()+1)+4u*(output->nCrtcs+output->nModes+output->nClones),output->nameLength};
        if(auto* m=resources.mode(crtc->mode))d.refresh_hz=refresh(*m);++count;if(!cb(context,d))return {};
    }
    return count?Status{}:Status{Error::unsupported};
#else
    (void)c;(void)screen;(void)cb;(void)context;return {Error::unsupported};
#endif
}
Status randr_modes(xcb_connection_t* c,xcb_screen_t* screen,std::uintptr_t id,ModeVisitor cb,void* context) noexcept {
#if __has_include(<X11/extensions/randrproto.h>)
    if(id>UINT32_MAX)return {Error::invalid_argument};Resources r;if(!r.init(c,screen->root))return {Error::unsupported};
    bool found=false;for(unsigned i=0;i<r.r->nOutputs;++i)found|=r.outputs[i]==id;if(!found)return {Error::unsupported};auto out=r.output(c,static_cast<std::uint32_t>(id));if(!out)return {Error::native_failure};
    const auto* ids=reinterpret_cast<const std::uint32_t*>(out.get()+1)+out->nCrtcs;xRRGetCrtcInfoReq cq{};cq.crtc=out->crtc;cq.configTimestamp=r.r->configTimestamp;auto crtc=out->crtc?request<xRRGetCrtcInfoReply>(c,X_RRGetCrtcInfo,cq):Reply<xRRGetCrtcInfoReply>{};for(unsigned i=0;i<out->nModes;++i)if(auto* m=r.mode(ids[i])){if(!cb(context,{m->width,m->height,0,refresh(*m),m->id,crtc&&crtc->mode==m->id,i<out->nPreferred}))break;}return {};
#else
    (void)c;(void)screen;(void)id;(void)cb;(void)context;return {Error::unsupported};
#endif
}
Result<DisplayCapabilities> randr_caps(xcb_connection_t* c,xcb_screen_t* screen,std::uintptr_t id) noexcept {
#if __has_include(<X11/extensions/randrproto.h>)
    if(id>UINT32_MAX)return std::unexpected(Status{Error::invalid_argument});Resources r;if(!r.init(c,screen->root))return std::unexpected(Status{Error::unsupported});
    bool found=false;for(unsigned i=0;i<r.r->nOutputs;++i)found|=r.outputs[i]==id;if(!found)return std::unexpected(Status{Error::invalid_argument});auto out=r.output(c,static_cast<std::uint32_t>(id));if(!out)return std::unexpected(Status{Error::native_failure});
    auto property=[&](const char* name,unsigned len){Reply<xcb_intern_atom_reply_t> atom(xcb_intern_atom_reply(c,xcb_intern_atom(c,1,len,name),nullptr));if(!atom||!atom->atom)return Reply<xRRGetOutputPropertyReply>{};xRRGetOutputPropertyReq q{};q.output=id;q.property=atom->atom;q.longLength=8192;return request<xRRGetOutputPropertyReply>(c,X_RRGetOutputProperty,q);};
    DisplayCapabilities d{};
    if(auto edid=property("EDID",4);edid&&edid->format==8&&!edid->bytesAfter&&edid->nItems<=total(edid->length)-32){if(auto parsed=parse_edid({reinterpret_cast<const std::uint8_t*>(edid.get()+1),edid->nItems}))d=*parsed;}
    if(auto v=property("vrr_capable",11);v&&v->format==32&&v->nItems==1&&v->length>=1&&v->propertyType==XCB_ATOM_INTEGER){auto n=*reinterpret_cast<const std::uint32_t*>(v.get()+1);if(n<=1)d.vrr_supported=n?Support::yes:Support::no;}
    if(out->mmWidth)d.physical_width_mm=out->mmWidth;if(out->mmHeight)d.physical_height_mm=out->mmHeight;
    if(out->crtc){xRRGetCrtcInfoReq q{};q.crtc=out->crtc;q.configTimestamp=r.r->configTimestamp;auto crtc=request<xRRGetCrtcInfoReply>(c,X_RRGetCrtcInfo,q);if(crtc&&!crtc->status){auto rot=crtc->rotation;d.mirrored=(rot&(RR_Reflect_X|RR_Reflect_Y))!=0;switch(rot&15){case RR_Rotate_0:d.rotation=DisplayRotation::normal;break;case RR_Rotate_90:d.rotation=DisplayRotation::rotate90;break;case RR_Rotate_180:d.rotation=DisplayRotation::rotate180;break;case RR_Rotate_270:d.rotation=DisplayRotation::rotate270;break;}}}
    return d;
#else
    (void)c;(void)screen;(void)id;return std::unexpected(Status{Error::unsupported});
#endif
}
Status randr_set_mode(xcb_connection_t* c,xcb_screen_t* screen,std::uintptr_t id,const DisplayMode& mode) noexcept {
#if __has_include(<X11/extensions/randrproto.h>)
    if(id>UINT32_MAX||!mode.native_id||mode.native_id>UINT32_MAX)return {Error::invalid_argument};Resources r;if(!r.init(c,screen->root))return {Error::unsupported};
    auto out=r.output(c,id);if(!out||!out->crtc)return {Error::invalid_argument};const auto* ids=reinterpret_cast<const std::uint32_t*>(out.get()+1)+out->nCrtcs;
    if(std::find(ids,ids+out->nModes,mode.native_id)==ids+out->nModes)return {Error::invalid_argument};auto* m=r.mode(mode.native_id);if(!m||m->width!=mode.width||m->height!=mode.height)return {Error::invalid_argument};
    xRRGetCrtcInfoReq cq{};cq.crtc=out->crtc;cq.configTimestamp=r.r->configTimestamp;auto crtc=request<xRRGetCrtcInfoReply>(c,X_RRGetCrtcInfo,cq);if(!crtc||crtc->status)return {Error::native_failure};if(crtc->mode==m->id)return {};
    // Do not resize the desktop or silently affect cloned outputs.
    if(crtc->nOutput!=1)return {Error::unsupported};bool rotated=(crtc->rotation&(RR_Rotate_90|RR_Rotate_270))!=0;
    auto geo=Reply<xcb_get_geometry_reply_t>(xcb_get_geometry_reply(c,xcb_get_geometry(c,screen->root),nullptr));if(!geo)return {Error::native_failure};
    if(crtc->x<0||crtc->y<0||unsigned(crtc->x)+(rotated?m->height:m->width)>geo->width||unsigned(crtc->y)+(rotated?m->width:m->height)>geo->height)return {Error::unsupported};
    struct Q {xRRSetCrtcConfigReq req;std::uint32_t output;};static_assert(sizeof(Q)==32);Q q{};q.req.crtc=out->crtc;q.req.timestamp=XCB_CURRENT_TIME;q.req.configTimestamp=r.r->configTimestamp;q.req.x=crtc->x;q.req.y=crtc->y;q.req.mode=m->id;q.req.rotation=crtc->rotation;q.output=id;
    auto reply=request<xRRSetCrtcConfigReply>(c,X_RRSetCrtcConfig,q);if(!reply||reply->status)return {Error::native_failure,reply?reply->status:-1};return {};
#else
    (void)c;(void)screen;(void)id;(void)mode;return {Error::unsupported};
#endif
}
}
