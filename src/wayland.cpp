#include "native.hpp"
#include <wayland-client.h>
#include "xdg-shell-client-protocol.h"
#include <poll.h>
#include <cerrno>
#include <climits>
#include <cstring>
namespace tpl::detail {
namespace {
struct Display { wl_display* d{};wl_registry* registry{};wl_compositor* compositor{};xdg_wm_base* shell{}; };
struct W {Platform* p{};Window id{};wl_surface* surface{};xdg_surface* xdg{};xdg_toplevel* top{};int width{},height{};bool configured{},visible{};};
Display& display(Platform& p){return *static_cast<Display*>(NativeOps::data(p));}
W& win(std::uintptr_t n){return *reinterpret_cast<W*>(n);}
Status failure(Display& d){return {Error::native_failure,wl_display_get_error(d.d)};}
void ping(void*,xdg_wm_base* b,uint32_t serial){xdg_wm_base_pong(b,serial);}
const xdg_wm_base_listener shell_listener{ping};
void global(void* ptr,wl_registry* r,uint32_t name,const char* iface,uint32_t){auto& d=*static_cast<Display*>(ptr);if(!std::strcmp(iface,"wl_compositor")&&!d.compositor)d.compositor=static_cast<wl_compositor*>(wl_registry_bind(r,name,&wl_compositor_interface,1));else if(!std::strcmp(iface,"xdg_wm_base")&&!d.shell){d.shell=static_cast<xdg_wm_base*>(wl_registry_bind(r,name,&xdg_wm_base_interface,1));if(d.shell)xdg_wm_base_add_listener(d.shell,&shell_listener,nullptr);}}
void remove_global(void*,wl_registry*,uint32_t){}
const wl_registry_listener registry_listener{global,remove_global};
void configure(void* ptr,xdg_surface* s,uint32_t serial){auto& w=*static_cast<W*>(ptr);xdg_surface_ack_configure(s,serial);w.configured=true;NativeOps::event(*w.p,{EventType::resized,w.id,0,w.width,w.height});NativeOps::event(*w.p,{EventType::pixel_resized,w.id,0,w.width,w.height});}
const xdg_surface_listener surface_listener{configure};
void top_configure(void* ptr,xdg_toplevel*,int32_t width,int32_t height,wl_array* states){auto& w=*static_cast<W*>(ptr);if(width>0)w.width=width;if(height>0)w.height=height;bool maximized=false,fullscreen=false;auto* a=static_cast<uint32_t*>(states->data);for(size_t i=0;i<states->size/sizeof(uint32_t);++i)if(a[i]==XDG_TOPLEVEL_STATE_MAXIMIZED)maximized=true;else if(a[i]==XDG_TOPLEVEL_STATE_FULLSCREEN)fullscreen=true;NativeOps::event(*w.p,{maximized?EventType::maximized:EventType::restored,w.id});NativeOps::event(*w.p,{EventType::fullscreen_changed,w.id,0,fullscreen});}
void close(void* ptr,xdg_toplevel*){auto& w=*static_cast<W*>(ptr);NativeOps::event(*w.p,{EventType::close_requested,w.id});}
const xdg_toplevel_listener top_listener{top_configure,close};
void dispose(W* w){if(w->top)xdg_toplevel_destroy(w->top);if(w->xdg)xdg_surface_destroy(w->xdg);if(w->surface)wl_surface_destroy(w->surface);delete w;}
Status flush(Display& d){if(wl_display_flush(d.d)<0&&errno!=EAGAIN)return failure(d);return {};}
Status pump(Display& d,int timeout){while(wl_display_prepare_read(d.d)!=0){if(wl_display_dispatch_pending(d.d)<0)return failure(d);}auto out=wl_display_flush(d.d);if(out<0&&errno!=EAGAIN){wl_display_cancel_read(d.d);return failure(d);}pollfd fd{wl_display_get_fd(d.d),static_cast<short>(POLLIN|(out<0?POLLOUT:0)),0};int n=::poll(&fd,1,timeout);if(n>0&&(fd.revents&POLLIN)){if(wl_display_read_events(d.d)<0)return failure(d);}else wl_display_cancel_read(d.d);if(n<0&&errno!=EINTR)return {Error::native_failure,errno};if(n>0&&(fd.revents&(POLLERR|POLLHUP|POLLNVAL)))return {Error::native_failure};if(wl_display_dispatch_pending(d.d)<0)return failure(d);return flush(d);}
}
Status NativeOps::init(Platform& p) noexcept {if(config(p).raw_mouse)return {Error::unsupported};auto* d=new(std::nothrow) Display;if(!d)return {Error::out_of_memory};d->d=wl_display_connect(nullptr);if(!d->d){delete d;return {Error::native_failure,errno};}data(p)=d;d->registry=wl_display_get_registry(d->d);if(!d->registry||wl_registry_add_listener(d->registry,&registry_listener,d)<0||wl_display_roundtrip(d->d)<0||!d->compositor||!d->shell){shutdown(p);return {Error::native_failure};}return {};}
void NativeOps::shutdown(Platform& p) noexcept {auto* d=static_cast<Display*>(data(p));if(d->shell)xdg_wm_base_destroy(d->shell);if(d->compositor)wl_compositor_destroy(d->compositor);if(d->registry)wl_registry_destroy(d->registry);wl_display_disconnect(d->d);delete d;data(p)=nullptr;}
Result<std::uintptr_t> NativeOps::create(Platform& p,Window id,const WindowDesc& desc) noexcept {if(!desc.visible)return std::unexpected(Status{Error::unsupported});auto& d=display(p);auto* w=new(std::nothrow) W;if(!w)return std::unexpected(Status{Error::out_of_memory});w->p=&p;w->id=id;w->width=desc.width;w->height=desc.height;w->visible=true;w->surface=wl_compositor_create_surface(d.compositor);if(w->surface)w->xdg=xdg_wm_base_get_xdg_surface(d.shell,w->surface);if(w->xdg)w->top=xdg_surface_get_toplevel(w->xdg);if(!w->top){dispose(w);return std::unexpected(Status{Error::native_failure});}xdg_surface_add_listener(w->xdg,&surface_listener,w);xdg_toplevel_add_listener(w->top,&top_listener,w);xdg_toplevel_set_app_id(w->top,"tpl");auto n=reinterpret_cast<std::uintptr_t>(w);auto s=title(p,n,desc.title);if(s&&!desc.resizable){xdg_toplevel_set_min_size(w->top,w->width,w->height);xdg_toplevel_set_max_size(w->top,w->width,w->height);}if(s){wl_surface_commit(w->surface);for(int i=0;i<100&&!w->configured;++i){s=pump(d,50);if(!s)break;}if(!w->configured&&s)s={Error::native_failure};}if(!s){dispose(w);return std::unexpected(s);}return n;}
Status NativeOps::destroy(Platform& p,std::uintptr_t n) noexcept {dispose(&win(n));(void)flush(display(p));return {};}
Status NativeOps::resize(Platform&,std::uintptr_t,std::uint32_t,std::uint32_t) noexcept{return {Error::unsupported};}
Status NativeOps::show(Platform&,std::uintptr_t,bool) noexcept{return {Error::unsupported};}
Status NativeOps::title(Platform& p,std::uintptr_t n,std::string_view text) noexcept {auto& w=win(n);char local[256];char* b=local;if(text.size()>=sizeof(local)){if(text.size()==SIZE_MAX)return {Error::invalid_argument};b=new(std::nothrow) char[text.size()+1];if(!b)return {Error::out_of_memory};}if(!text.empty())std::memcpy(b,text.data(),text.size());b[text.size()]=0;xdg_toplevel_set_title(w.top,b);if(b!=local)delete[] b;return flush(display(p));}
Status NativeOps::poll(Platform& p) noexcept{return pump(display(p),0);}
Status NativeOps::wait(Platform& p,std::uint32_t ms) noexcept{auto& d=display(p);auto s=flush(d);if(!s)return s;pollfd fd{wl_display_get_fd(d.d),POLLIN,0};int n=::poll(&fd,1,ms>INT_MAX?INT_MAX:static_cast<int>(ms));if(n<0&&errno!=EINTR)return {Error::native_failure,errno};if(n>0&&(fd.revents&(POLLERR|POLLHUP|POLLNVAL)))return {Error::native_failure};return {};}
void* NativeOps::connection(Platform& p) noexcept{return display(p).d;}
std::uintptr_t NativeOps::surface_handle(Platform&,std::uintptr_t n) noexcept{return reinterpret_cast<std::uintptr_t>(win(n).surface);}
Status NativeOps::action(Platform& p,std::uintptr_t n,WindowAction a,std::int32_t v,std::int32_t) noexcept {auto& w=win(n);switch(a){case WindowAction::minimize:xdg_toplevel_set_minimized(w.top);break;case WindowAction::maximize:xdg_toplevel_set_maximized(w.top);break;case WindowAction::restore:xdg_toplevel_unset_maximized(w.top);xdg_toplevel_unset_fullscreen(w.top);break;case WindowAction::fullscreen:if(v)xdg_toplevel_set_fullscreen(w.top,nullptr);else xdg_toplevel_unset_fullscreen(w.top);break;case WindowAction::resizable:xdg_toplevel_set_min_size(w.top,v?0:w.width,v?0:w.height);xdg_toplevel_set_max_size(w.top,v?0:w.width,v?0:w.height);break;default:return {Error::unsupported};}wl_surface_commit(w.surface);return flush(display(p));}
}
