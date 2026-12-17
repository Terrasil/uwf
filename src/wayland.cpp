#include "native.hpp"
#include <wayland-client.h>
#include "xdg-shell-client-protocol.h"
#if UWF_WAYLAND_DECORATION
#include "xdg-decoration-client-protocol.h"
#endif
#include <poll.h>
#include <cerrno>
#include <climits>
#include <cstring>
#include <unistd.h>
namespace uwf::detail {
namespace {
struct Output {uint32_t id{};wl_output* proxy{};int32_t x{},y{},transform{},scale=1;DisplayMode current{};Buffer<DisplayMode,8> modes;};
struct TouchPoint {int32_t id{};Window window{};int32_t x{},y{};};
struct Display { wl_display* d{};wl_registry* registry{};wl_compositor* compositor{};xdg_wm_base* shell{};wl_seat* seat{};wl_keyboard* keyboard{};wl_pointer* pointer{};wl_touch* touch{};Platform* p{};Window pointer_window{},keyboard_window{},touch_window{};int x{},y{}; Buffer<Output*,4> outputs;Buffer<TouchPoint,8> touches;Status registry_error{};
#if UWF_WAYLAND_DECORATION
 zxdg_decoration_manager_v1* decorations{};
#endif
 };
struct W {Platform* p{};Window id{};wl_surface* surface{};xdg_surface* xdg{};xdg_toplevel* top{};int width{},height{};bool configured{},visible{};
#if UWF_WAYLAND_DECORATION
 zxdg_toplevel_decoration_v1* decoration{};
 uint32_t decoration_mode{};
#endif
};
Display& display(Platform& p){return *static_cast<Display*>(NativeOps::data(p));}
W& win(std::uintptr_t n){return *reinterpret_cast<W*>(n);}
Status failure(Display& d){return {Error::native_failure,wl_display_get_error(d.d)};}
void ping(void*,xdg_wm_base* b,uint32_t serial){xdg_wm_base_pong(b,serial);}
const xdg_wm_base_listener shell_listener{ping};
Window surface_window(wl_surface* surface){auto* w=static_cast<W*>(wl_surface_get_user_data(surface));return w?w->id:0;}
void keymap(void*,wl_keyboard*,uint32_t,int fd,uint32_t){if(fd>=0)::close(fd);} // physical keys only; XKB/IME not yet integrated
void key_enter(void* ptr,wl_keyboard*,uint32_t,wl_surface* surface,wl_array* keys){auto& d=*static_cast<Display*>(ptr);d.keyboard_window=surface_window(surface);if(!d.keyboard_window)return;NativeOps::event(*d.p,{EventType::focus_gained,d.keyboard_window});auto* codes=static_cast<uint32_t*>(keys->data);for(size_t i=0;i<keys->size/sizeof(uint32_t);++i)NativeOps::event(*d.p,{EventType::key_down,d.keyboard_window,0,0,0,static_cast<uint32_t>(key_from_evdev(codes[i])),codes[i]});}
void key_leave(void* ptr,wl_keyboard*,uint32_t,wl_surface*){auto& d=*static_cast<Display*>(ptr);if(d.keyboard_window)NativeOps::event(*d.p,{EventType::focus_lost,d.keyboard_window});d.keyboard_window=0;}
void key(void* ptr,wl_keyboard*,uint32_t,uint32_t,uint32_t code,uint32_t state){auto& d=*static_cast<Display*>(ptr);if(d.keyboard_window)NativeOps::event(*d.p,{state==WL_KEYBOARD_KEY_STATE_PRESSED?EventType::key_down:EventType::key_up,d.keyboard_window,0,0,0,static_cast<uint32_t>(key_from_evdev(code)),code});}
void modifiers(void*,wl_keyboard*,uint32_t,uint32_t,uint32_t,uint32_t,uint32_t){}
const wl_keyboard_listener keyboard_listener{keymap,key_enter,key_leave,key,modifiers};
void pointer_enter(void* ptr,wl_pointer*,uint32_t,wl_surface* surface,wl_fixed_t x,wl_fixed_t y){auto& d=*static_cast<Display*>(ptr);d.pointer_window=surface_window(surface);d.x=wl_fixed_to_int(x);d.y=wl_fixed_to_int(y);if(d.pointer_window){NativeOps::event(*d.p,{EventType::mouse_enter,d.pointer_window,0,d.x,d.y});NativeOps::event(*d.p,{EventType::mouse_move,d.pointer_window,0,d.x,d.y});}}
void pointer_leave(void* ptr,wl_pointer*,uint32_t,wl_surface*){auto& d=*static_cast<Display*>(ptr);if(d.pointer_window)NativeOps::event(*d.p,{EventType::mouse_leave,d.pointer_window});d.pointer_window=0;}
void pointer_motion(void* ptr,wl_pointer*,uint32_t,wl_fixed_t x,wl_fixed_t y){auto& d=*static_cast<Display*>(ptr);d.x=wl_fixed_to_int(x);d.y=wl_fixed_to_int(y);if(d.pointer_window)NativeOps::event(*d.p,{EventType::mouse_move,d.pointer_window,0,d.x,d.y});}
void pointer_button(void* ptr,wl_pointer*,uint32_t,uint32_t,uint32_t button,uint32_t state){auto& d=*static_cast<Display*>(ptr);uint32_t code;switch(button){case 0x110:code=0;break;case 0x111:code=2;break;case 0x112:code=1;break;case 0x113:code=3;break;case 0x114:code=4;break;default:if(button>=0x115&&button<=0x117)code=button-0x110;else code=button;break;}if(d.pointer_window)NativeOps::event(*d.p,{state==WL_POINTER_BUTTON_STATE_PRESSED?EventType::mouse_down:EventType::mouse_up,d.pointer_window,0,d.x,d.y,code,button});}
void pointer_axis(void* ptr,wl_pointer*,uint32_t,uint32_t axis,wl_fixed_t value){auto& d=*static_cast<Display*>(ptr);if(!d.pointer_window)return;int n=wl_fixed_to_int(value);NativeOps::event(*d.p,{EventType::scroll,d.pointer_window,0,axis==WL_POINTER_AXIS_HORIZONTAL_SCROLL?n:0,axis==WL_POINTER_AXIS_VERTICAL_SCROLL?-n:0});}
const wl_pointer_listener pointer_listener{pointer_enter,pointer_leave,pointer_motion,pointer_button,pointer_axis};
void touch_down(void* ptr,wl_touch*,uint32_t,uint32_t,wl_surface* surface,int32_t id,wl_fixed_t x,wl_fixed_t y){auto& d=*static_cast<Display*>(ptr);TouchPoint t{id,surface_window(surface),wl_fixed_to_int(x),wl_fixed_to_int(y)};if(!t.window)return;if(!d.touches.push(t)){d.registry_error={Error::out_of_memory};return;}NativeOps::event(*d.p,{EventType::touch_down,t.window,0,t.x,t.y,static_cast<uint32_t>(id)});}
void touch_up(void* ptr,wl_touch*,uint32_t,uint32_t,int32_t id){auto& d=*static_cast<Display*>(ptr);for(size_t i=0;i<d.touches.size();++i)if(d.touches[i].id==id){auto t=d.touches[i];NativeOps::event(*d.p,{EventType::touch_up,t.window,0,t.x,t.y,static_cast<uint32_t>(id)});d.touches.erase(i);break;}}
void touch_motion(void* ptr,wl_touch*,uint32_t,int32_t id,wl_fixed_t x,wl_fixed_t y){auto& d=*static_cast<Display*>(ptr);for(auto& t:d.touches.view())if(t.id==id){t.x=wl_fixed_to_int(x);t.y=wl_fixed_to_int(y);NativeOps::event(*d.p,{EventType::touch_move,t.window,0,t.x,t.y,static_cast<uint32_t>(id)});break;}}
void touch_frame(void*,wl_touch*){}
void touch_cancel(void* ptr,wl_touch*){auto& d=*static_cast<Display*>(ptr);for(auto t:d.touches.view())NativeOps::event(*d.p,{EventType::touch_cancel,t.window,0,t.x,t.y,static_cast<uint32_t>(t.id)});d.touches.clear();}
const wl_touch_listener touch_listener{touch_down,touch_up,touch_motion,touch_frame,touch_cancel};
void output_geometry(void* ptr,wl_output*,int32_t x,int32_t y,int32_t,int32_t,int32_t,const char*,const char*,int32_t transform){auto& o=*static_cast<Output*>(ptr);o.x=x;o.y=y;o.transform=transform;}
void output_mode(void* ptr,wl_output*,uint32_t flags,int32_t width,int32_t height,int32_t refresh){if(width<=0||height<=0)return;auto& o=*static_cast<Output*>(ptr);DisplayMode m{static_cast<uint32_t>(width),static_cast<uint32_t>(height),0,refresh/1000.f};m.current=bool(flags&WL_OUTPUT_MODE_CURRENT);m.preferred=bool(flags&WL_OUTPUT_MODE_PREFERRED);if(m.current){o.current=m;for(auto& old:o.modes.view())old.current=false;}for(auto& old:o.modes.view())if(old.width==m.width&&old.height==m.height&&old.refresh_hz==m.refresh_hz){old=m;return;}(void)o.modes.push(m);}
void output_done(void*,wl_output*){}
void output_scale(void* ptr,wl_output*,int32_t factor){static_cast<Output*>(ptr)->scale=std::max(1,factor);}
const wl_output_listener output_listener{output_geometry,output_mode,output_done,output_scale};
void seat_caps(void* ptr,wl_seat* seat,uint32_t caps){auto& d=*static_cast<Display*>(ptr);if((caps&WL_SEAT_CAPABILITY_KEYBOARD)&&!d.keyboard){d.keyboard=wl_seat_get_keyboard(seat);if(d.keyboard)wl_keyboard_add_listener(d.keyboard,&keyboard_listener,&d);}else if(!(caps&WL_SEAT_CAPABILITY_KEYBOARD)&&d.keyboard){key_leave(&d,d.keyboard,0,nullptr);wl_keyboard_destroy(d.keyboard);d.keyboard=nullptr;}if((caps&WL_SEAT_CAPABILITY_POINTER)&&!d.pointer){d.pointer=wl_seat_get_pointer(seat);if(d.pointer)wl_pointer_add_listener(d.pointer,&pointer_listener,&d);}else if(!(caps&WL_SEAT_CAPABILITY_POINTER)&&d.pointer){pointer_leave(&d,d.pointer,0,nullptr);wl_pointer_destroy(d.pointer);d.pointer=nullptr;}if((caps&WL_SEAT_CAPABILITY_TOUCH)&&!d.touch){d.touch=wl_seat_get_touch(seat);if(d.touch)wl_touch_add_listener(d.touch,&touch_listener,&d);}else if(!(caps&WL_SEAT_CAPABILITY_TOUCH)&&d.touch){touch_cancel(&d,d.touch);wl_touch_destroy(d.touch);d.touch=nullptr;}}
const wl_seat_listener seat_listener{seat_caps};
void global(void* ptr,wl_registry* r,uint32_t name,const char* iface,uint32_t version){auto& d=*static_cast<Display*>(ptr);if(!std::strcmp(iface,"wl_compositor")&&!d.compositor)d.compositor=static_cast<wl_compositor*>(wl_registry_bind(r,name,&wl_compositor_interface,1));else if(!std::strcmp(iface,"xdg_wm_base")&&!d.shell){d.shell=static_cast<xdg_wm_base*>(wl_registry_bind(r,name,&xdg_wm_base_interface,1));if(d.shell)xdg_wm_base_add_listener(d.shell,&shell_listener,nullptr);}
#if UWF_WAYLAND_DECORATION
else if(!std::strcmp(iface,"zxdg_decoration_manager_v1")&&!d.decorations){d.decorations=static_cast<zxdg_decoration_manager_v1*>(wl_registry_bind(r,name,&zxdg_decoration_manager_v1_interface,1));}
#endif
else if(!std::strcmp(iface,"wl_seat")&&!d.seat){d.seat=static_cast<wl_seat*>(wl_registry_bind(r,name,&wl_seat_interface,1));if(d.seat)wl_seat_add_listener(d.seat,&seat_listener,&d);}else if(!std::strcmp(iface,"wl_output")){auto* o=new(std::nothrow) Output;if(!o){d.registry_error={Error::out_of_memory};return;}o->id=name;o->proxy=static_cast<wl_output*>(wl_registry_bind(r,name,&wl_output_interface,std::min(version,2u)));if(!o->proxy||!d.outputs.push(o)){if(o->proxy)wl_output_destroy(o->proxy);delete o;d.registry_error={Error::out_of_memory};return;}wl_output_add_listener(o->proxy,&output_listener,o);}}
void remove_global(void* ptr,wl_registry*,uint32_t id){auto& d=*static_cast<Display*>(ptr);for(size_t i=0;i<d.outputs.size();++i)if(d.outputs[i]->id==id){auto* o=d.outputs[i];wl_output_destroy(o->proxy);delete o;d.outputs.erase(i);break;}}
const wl_registry_listener registry_listener{global,remove_global};
void configure(void* ptr,xdg_surface* s,uint32_t serial){auto& w=*static_cast<W*>(ptr);xdg_surface_ack_configure(s,serial);w.configured=true;NativeOps::event(*w.p,{EventType::resized,w.id,0,w.width,w.height});NativeOps::event(*w.p,{EventType::pixel_resized,w.id,0,w.width,w.height});}
const xdg_surface_listener surface_listener{configure};
void top_configure(void* ptr,xdg_toplevel*,int32_t width,int32_t height,wl_array* states){auto& w=*static_cast<W*>(ptr);if(width>0)w.width=width;if(height>0)w.height=height;bool maximized=false,fullscreen=false;auto* a=static_cast<uint32_t*>(states->data);for(size_t i=0;i<states->size/sizeof(uint32_t);++i)if(a[i]==XDG_TOPLEVEL_STATE_MAXIMIZED)maximized=true;else if(a[i]==XDG_TOPLEVEL_STATE_FULLSCREEN)fullscreen=true;NativeOps::event(*w.p,{maximized?EventType::maximized:EventType::restored,w.id});NativeOps::event(*w.p,{EventType::fullscreen_changed,w.id,0,fullscreen});}
void close(void* ptr,xdg_toplevel*){auto& w=*static_cast<W*>(ptr);NativeOps::event(*w.p,{EventType::close_requested,w.id});}
const xdg_toplevel_listener top_listener{top_configure,close};
#if UWF_WAYLAND_DECORATION
void decoration_configure(void* ptr,zxdg_toplevel_decoration_v1*,uint32_t mode){static_cast<W*>(ptr)->decoration_mode=mode;}
const zxdg_toplevel_decoration_v1_listener decoration_listener{decoration_configure};
#endif
void dispose(W* w){
#if UWF_WAYLAND_DECORATION
if(w->decoration)zxdg_toplevel_decoration_v1_destroy(w->decoration);
#endif
if(w->top)xdg_toplevel_destroy(w->top);if(w->xdg)xdg_surface_destroy(w->xdg);if(w->surface)wl_surface_destroy(w->surface);delete w;}
Status flush(Display& d){if(wl_display_flush(d.d)<0&&errno!=EAGAIN)return failure(d);return {};}
Status pump(Display& d,int timeout){while(wl_display_prepare_read(d.d)!=0){if(wl_display_dispatch_pending(d.d)<0)return failure(d);}auto out=wl_display_flush(d.d);if(out<0&&errno!=EAGAIN){wl_display_cancel_read(d.d);return failure(d);}pollfd fd{wl_display_get_fd(d.d),static_cast<short>(POLLIN|(out<0?POLLOUT:0)),0};int n=::poll(&fd,1,timeout);if(n>0&&(fd.revents&POLLIN)){if(wl_display_read_events(d.d)<0)return failure(d);}else wl_display_cancel_read(d.d);if(n<0&&errno!=EINTR)return {Error::native_failure,errno};if(n>0&&(fd.revents&(POLLERR|POLLHUP|POLLNVAL)))return {Error::native_failure};if(wl_display_dispatch_pending(d.d)<0)return failure(d);return flush(d);}
}
Status NativeOps::init(Platform& p) noexcept {if(config(p).raw_mouse)return {Error::unsupported};auto* d=new(std::nothrow) Display;if(!d)return {Error::out_of_memory};d->p=&p;d->d=wl_display_connect(nullptr);if(!d->d){delete d;return {Error::native_failure,errno};}data(p)=d;d->registry=wl_display_get_registry(d->d);if(!d->registry||wl_registry_add_listener(d->registry,&registry_listener,d)<0||wl_display_roundtrip(d->d)<0||!d->compositor||!d->shell||wl_display_roundtrip(d->d)<0){shutdown(p);return {Error::native_failure};}if(!d->registry_error){auto s=d->registry_error;shutdown(p);return s;}return {};}
void NativeOps::shutdown(Platform& p) noexcept {auto* d=static_cast<Display*>(data(p));for(auto* o:d->outputs.view()){wl_output_destroy(o->proxy);delete o;}if(d->touch)wl_touch_destroy(d->touch);if(d->keyboard)wl_keyboard_destroy(d->keyboard);if(d->pointer)wl_pointer_destroy(d->pointer);if(d->seat)wl_seat_destroy(d->seat);
#if UWF_WAYLAND_DECORATION
if(d->decorations)zxdg_decoration_manager_v1_destroy(d->decorations);
#endif
if(d->shell)xdg_wm_base_destroy(d->shell);if(d->compositor)wl_compositor_destroy(d->compositor);if(d->registry)wl_registry_destroy(d->registry);wl_display_disconnect(d->d);delete d;data(p)=nullptr;}
Result<std::uintptr_t> NativeOps::create(Platform& p,Window id,const WindowDesc& desc) noexcept {if(!desc.visible)return std::unexpected(Status{Error::unsupported});auto& d=display(p);auto* w=new(std::nothrow) W;if(!w)return std::unexpected(Status{Error::out_of_memory});w->p=&p;w->id=id;w->width=desc.width;w->height=desc.height;w->visible=true;w->surface=wl_compositor_create_surface(d.compositor);if(w->surface)wl_surface_set_user_data(w->surface,w);if(w->surface)w->xdg=xdg_wm_base_get_xdg_surface(d.shell,w->surface);if(w->xdg)w->top=xdg_surface_get_toplevel(w->xdg);if(!w->top){dispose(w);return std::unexpected(Status{Error::native_failure});}xdg_surface_add_listener(w->xdg,&surface_listener,w);xdg_toplevel_add_listener(w->top,&top_listener,w);xdg_toplevel_set_app_id(w->top,"uwf");
#if UWF_WAYLAND_DECORATION
if(d.decorations){w->decoration=zxdg_decoration_manager_v1_get_toplevel_decoration(d.decorations,w->top);if(!w->decoration){dispose(w);return std::unexpected(Status{Error::out_of_memory});}zxdg_toplevel_decoration_v1_add_listener(w->decoration,&decoration_listener,w);zxdg_toplevel_decoration_v1_set_mode(w->decoration,ZXDG_TOPLEVEL_DECORATION_V1_MODE_SERVER_SIDE);}
#endif
auto n=reinterpret_cast<std::uintptr_t>(w);auto s=title(p,n,desc.title);if(s&&!desc.resizable){xdg_toplevel_set_min_size(w->top,w->width,w->height);xdg_toplevel_set_max_size(w->top,w->width,w->height);}if(s){wl_surface_commit(w->surface);for(int i=0;i<100&&!w->configured;++i){s=pump(d,50);if(!s)break;}if(!w->configured&&s)s={Error::native_failure};}if(!s){dispose(w);return std::unexpected(s);}return n;}
Status NativeOps::destroy(Platform& p,std::uintptr_t n) noexcept {auto& d=display(p);auto id=win(n).id;if(d.pointer_window==id)d.pointer_window=0;if(d.keyboard_window==id)d.keyboard_window=0;for(size_t i=d.touches.size();i>0;--i)if(d.touches[i-1].window==id)d.touches.erase(i-1);dispose(&win(n));(void)flush(display(p));return {};}
Status NativeOps::resize(Platform&,std::uintptr_t,std::uint32_t,std::uint32_t) noexcept{return {Error::unsupported};}
Status NativeOps::show(Platform&,std::uintptr_t,bool) noexcept{return {Error::unsupported};}
Status NativeOps::title(Platform& p,std::uintptr_t n,std::string_view text) noexcept {auto& w=win(n);char local[256];char* b=local;if(text.size()>=sizeof(local)){if(text.size()==SIZE_MAX)return {Error::invalid_argument};b=new(std::nothrow) char[text.size()+1];if(!b)return {Error::out_of_memory};}if(!text.empty())std::memcpy(b,text.data(),text.size());b[text.size()]=0;xdg_toplevel_set_title(w.top,b);if(b!=local)delete[] b;return flush(display(p));}
Status NativeOps::poll(Platform& p) noexcept{auto& d=display(p);auto s=pump(d,0);if(!s)return s;return std::exchange(d.registry_error,Status{});}
Status NativeOps::wait(Platform& p,std::uint32_t ms) noexcept {
 auto& d=display(p);if(wl_display_prepare_read(d.d)!=0)return {};int out=wl_display_flush(d.d);if(out<0&&errno!=EAGAIN){wl_display_cancel_read(d.d);return failure(d);}
 pollfd fds[2]{{wl_display_get_fd(d.d),static_cast<short>(POLLIN|(out<0?POLLOUT:0)),0},{static_cast<int>(wake_handle(p)),POLLIN,0}};
 int n=::poll(fds,threading_enabled?2:1,ms==UINT32_MAX?-1:static_cast<int>(std::min(ms,static_cast<uint32_t>(INT_MAX))));auto err=errno;
 if(n>0&&(fds[0].revents&POLLIN)){if(wl_display_read_events(d.d)<0)return failure(d);}else wl_display_cancel_read(d.d);
 if(n<0&&err!=EINTR)return {Error::native_failure,err};for(auto& f:fds)if(f.revents&(POLLERR|POLLHUP|POLLNVAL))return {Error::native_failure};return {};
}
void* NativeOps::connection(Platform& p) noexcept{return display(p).d;}
std::uintptr_t NativeOps::surface_handle(Platform&,std::uintptr_t n) noexcept{return reinterpret_cast<std::uintptr_t>(win(n).surface);}
Status NativeOps::action(Platform& p,std::uintptr_t n,WindowAction a,std::int32_t v,std::int32_t) noexcept {auto& w=win(n);switch(a){case WindowAction::minimize:xdg_toplevel_set_minimized(w.top);break;case WindowAction::maximize:xdg_toplevel_set_maximized(w.top);break;case WindowAction::restore:xdg_toplevel_unset_maximized(w.top);xdg_toplevel_unset_fullscreen(w.top);break;case WindowAction::fullscreen:if(v)xdg_toplevel_set_fullscreen(w.top,nullptr);else xdg_toplevel_unset_fullscreen(w.top);break;case WindowAction::resizable:xdg_toplevel_set_min_size(w.top,v?0:w.width,v?0:w.height);xdg_toplevel_set_max_size(w.top,v?0:w.width,v?0:w.height);break;default:return {Error::unsupported};}wl_surface_commit(w.surface);return flush(display(p));}
}
namespace uwf::detail {
Status NativeOps::limits(Platform& p,std::uintptr_t n,SizeLimits l) noexcept {auto& w=win(n);xdg_toplevel_set_min_size(w.top,l.min_width,l.min_height);xdg_toplevel_set_max_size(w.top,l.max_width,l.max_height);wl_surface_commit(w.surface);return flush(display(p));}
}
namespace uwf::detail {
Status NativeOps::displays(Platform& p,DisplayVisitor cb,void* context) noexcept {for(auto* o:display(p).outputs.view()){if(!o->current.width)continue;DisplayInfo d{};d.id=o->id;d.scale=o->scale;d.pixel_width=o->current.width;d.pixel_height=o->current.height;d.refresh_hz=o->current.refresh_hz;bool rotated=o->transform==WL_OUTPUT_TRANSFORM_90||o->transform==WL_OUTPUT_TRANSFORM_270||o->transform==WL_OUTPUT_TRANSFORM_FLIPPED_90||o->transform==WL_OUTPUT_TRANSFORM_FLIPPED_270;d.bounds={o->x,o->y,(rotated?d.pixel_height:d.pixel_width)/static_cast<uint32_t>(o->scale),(rotated?d.pixel_width:d.pixel_height)/static_cast<uint32_t>(o->scale)};if(!cb(context,d))break;}return {};}
Status NativeOps::modes(Platform& p,std::uintptr_t id,ModeVisitor cb,void* context) noexcept {for(auto* o:display(p).outputs.view())if(o->id==id){for(auto& m:o->modes.view())if(!cb(context,m))break;return {};}return {Error::invalid_argument};}
Result<WindowMetrics> NativeOps::metrics(Platform&,std::uintptr_t) noexcept {return std::unexpected(Status{Error::unsupported});}
}

namespace uwf::detail {
Result<DisplayCapabilities> NativeOps::display_caps(Platform& p,std::uintptr_t id) noexcept {for(auto* o:display(p).outputs.view())if(o->id==id){DisplayCapabilities d{};d.mirrored=o->transform>=WL_OUTPUT_TRANSFORM_FLIPPED;switch(o->transform%4){case 0:d.rotation=DisplayRotation::normal;break;case 1:d.rotation=DisplayRotation::rotate90;break;case 2:d.rotation=DisplayRotation::rotate180;break;case 3:d.rotation=DisplayRotation::rotate270;break;}return d;}return std::unexpected(Status{Error::invalid_argument});}
}
