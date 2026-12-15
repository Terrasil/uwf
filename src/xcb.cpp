#include "native.hpp"
#include <xcb/xcb.h>
#include <cstdlib>
#include <cstring>
#include <poll.h>
#include <cerrno>
#include <climits>
namespace tpl::detail {
namespace {
struct Xcb {xcb_connection_t* c{};xcb_screen_t* screen{};xcb_atom_t protocols{},delete_window{},utf8{},net_name{};};
Xcb& x(Platform& p){return *static_cast<Xcb*>(NativeOps::data(p));}
Status checked(Xcb& d,xcb_void_cookie_t cookie){auto* e=xcb_request_check(d.c,cookie);if(!e)return {};Status s{Error::native_failure,e->error_code};std::free(e);return s;}
xcb_atom_t atom(Xcb& d,const char* s){auto c=xcb_intern_atom(d.c,0,static_cast<uint16_t>(std::strlen(s)),s);auto* r=xcb_intern_atom_reply(d.c,c,nullptr);if(!r)return XCB_ATOM_NONE;auto a=r->atom;std::free(r);return a;}
}
Status NativeOps::init(Platform& p) noexcept {if(config(p).raw_mouse)return {Error::unsupported};auto* d=new(std::nothrow) Xcb;if(!d)return {Error::out_of_memory};int n=0;d->c=xcb_connect(nullptr,&n);auto err=xcb_connection_has_error(d->c);if(err){xcb_disconnect(d->c);delete d;return {Error::native_failure,err};}auto it=xcb_setup_roots_iterator(xcb_get_setup(d->c));while(n--&&it.rem)xcb_screen_next(&it);if(!it.rem){xcb_disconnect(d->c);delete d;return {Error::native_failure};}d->screen=it.data;d->protocols=atom(*d,"WM_PROTOCOLS");d->delete_window=atom(*d,"WM_DELETE_WINDOW");d->utf8=atom(*d,"UTF8_STRING");d->net_name=atom(*d,"_NET_WM_NAME");if(!d->protocols||!d->delete_window||!d->utf8||!d->net_name){xcb_disconnect(d->c);delete d;return {Error::native_failure};}data(p)=d;return {};}
void NativeOps::shutdown(Platform& p) noexcept {auto* d=static_cast<Xcb*>(data(p));xcb_disconnect(d->c);delete d;data(p)=nullptr;}
Result<std::uintptr_t> NativeOps::create(Platform& p,Window,const WindowDesc& desc) noexcept {auto& d=x(p);auto w=xcb_generate_id(d.c);uint32_t values[]={d.screen->black_pixel,XCB_EVENT_MASK_STRUCTURE_NOTIFY|XCB_EVENT_MASK_FOCUS_CHANGE|XCB_EVENT_MASK_KEY_PRESS|XCB_EVENT_MASK_KEY_RELEASE|XCB_EVENT_MASK_BUTTON_PRESS|XCB_EVENT_MASK_BUTTON_RELEASE|XCB_EVENT_MASK_POINTER_MOTION};auto s=checked(d,xcb_create_window_checked(d.c,XCB_COPY_FROM_PARENT,w,d.screen->root,0,0,static_cast<uint16_t>(desc.width),static_cast<uint16_t>(desc.height),0,XCB_WINDOW_CLASS_INPUT_OUTPUT,d.screen->root_visual,XCB_CW_BACK_PIXEL|XCB_CW_EVENT_MASK,values));if(!s)return std::unexpected(s);
    s=checked(d,xcb_change_property_checked(d.c,XCB_PROP_MODE_REPLACE,w,d.protocols,XCB_ATOM_ATOM,32,1,&d.delete_window));if(s)s=title(p,w,desc.title);
    if(s&&!desc.resizable){uint32_t hints[18]{};hints[0]=(1u<<4)|(1u<<5);hints[5]=hints[7]=desc.width;hints[6]=hints[8]=desc.height;s=checked(d,xcb_change_property_checked(d.c,XCB_PROP_MODE_REPLACE,w,XCB_ATOM_WM_NORMAL_HINTS,XCB_ATOM_WM_SIZE_HINTS,32,18,hints));}
    if(s&&desc.visible)s=show(p,w,true);if(!s){xcb_destroy_window(d.c,w);xcb_flush(d.c);return std::unexpected(s);}return w;}
Status NativeOps::destroy(Platform& p,std::uintptr_t w) noexcept {auto& d=x(p);return checked(d,xcb_destroy_window_checked(d.c,static_cast<xcb_window_t>(w)));}
Status NativeOps::resize(Platform& p,std::uintptr_t w,std::uint32_t a,std::uint32_t b) noexcept {auto& d=x(p);uint32_t v[]={a,b};return checked(d,xcb_configure_window_checked(d.c,static_cast<xcb_window_t>(w),XCB_CONFIG_WINDOW_WIDTH|XCB_CONFIG_WINDOW_HEIGHT,v));}
Status NativeOps::show(Platform& p,std::uintptr_t w,bool b) noexcept {auto& d=x(p);return checked(d,b?xcb_map_window_checked(d.c,static_cast<xcb_window_t>(w)):xcb_unmap_window_checked(d.c,static_cast<xcb_window_t>(w)));}
Status NativeOps::title(Platform& p,std::uintptr_t w,std::string_view t) noexcept {auto& d=x(p);if(t.size()>UINT32_MAX)return {Error::invalid_argument};return checked(d,xcb_change_property_checked(d.c,XCB_PROP_MODE_REPLACE,static_cast<xcb_window_t>(w),d.net_name,d.utf8,8,static_cast<uint32_t>(t.size()),t.data()));}
void* NativeOps::connection(Platform& p) noexcept{return x(p).c;}
Status NativeOps::poll(Platform& p) noexcept {auto& d=x(p);while(auto* e=xcb_poll_for_event(d.c)){auto type=e->response_type&0x7f;Event v{};xcb_window_t w{};bool send=true;switch(type){
case 0:{auto* a=reinterpret_cast<xcb_generic_error_t*>(e);auto s=Status{Error::native_failure,a->error_code};std::free(e);return s;}
case XCB_CLIENT_MESSAGE:{auto* a=reinterpret_cast<xcb_client_message_event_t*>(e);w=a->window;v.type=EventType::close_requested;send=a->type==d.protocols&&a->format==32&&a->data.data32[0]==d.delete_window;break;}
case XCB_CONFIGURE_NOTIFY:{auto* a=reinterpret_cast<xcb_configure_notify_event_t*>(e);w=a->window;v.window=lookup(p,w);if(v.window){v.type=EventType::resized;v.a=a->width;v.b=a->height;event(p,v);v.type=EventType::pixel_resized;event(p,v);v.type=EventType::moved;v.a=a->x;v.b=a->y;}break;}
case XCB_FOCUS_IN:case XCB_FOCUS_OUT:{auto* a=reinterpret_cast<xcb_focus_in_event_t*>(e);w=a->event;v.type=type==XCB_FOCUS_IN?EventType::focus_gained:EventType::focus_lost;break;}
case XCB_KEY_PRESS:case XCB_KEY_RELEASE:{auto* a=reinterpret_cast<xcb_key_press_event_t*>(e);w=a->event;v.type=type==XCB_KEY_PRESS?EventType::key_down:EventType::key_up;v.code=a->detail;break;}
case XCB_BUTTON_PRESS:case XCB_BUTTON_RELEASE:{auto* a=reinterpret_cast<xcb_button_press_event_t*>(e);w=a->event;if(a->detail>=4&&a->detail<=7){send=type==XCB_BUTTON_PRESS;v.type=EventType::scroll;if(a->detail<=5)v.b=a->detail==4?120:-120;else v.a=a->detail==6?-120:120;}else{v.type=type==XCB_BUTTON_PRESS?EventType::mouse_down:EventType::mouse_up;v.code=a->detail<=3?a->detail-1:a->detail-5;}break;}
case XCB_MOTION_NOTIFY:{auto* a=reinterpret_cast<xcb_motion_notify_event_t*>(e);w=a->event;v.type=EventType::mouse_move;v.a=a->event_x;v.b=a->event_y;break;}
default:send=false;break;}
if(send&&(v.window=lookup(p,w)))event(p,v);std::free(e);}
if(auto err=xcb_connection_has_error(d.c))return {Error::native_failure,err};return {};}
}

namespace tpl::detail {
Status NativeOps::wait(Platform& p,std::uint32_t ms) noexcept {auto& d=x(p);pollfd fd{xcb_get_file_descriptor(d.c),POLLIN,0};auto n=::poll(&fd,1,ms>INT_MAX?INT_MAX:static_cast<int>(ms));if(n<0&&errno!=EINTR)return {Error::native_failure,errno};return {};}
Status NativeOps::action(Platform& p,std::uintptr_t w,WindowAction a,std::int32_t v,std::int32_t b) noexcept {auto& d=x(p);auto id=static_cast<xcb_window_t>(w);
 auto state=[&](const char* first,const char* second,int mode){auto prop=atom(d,"_NET_WM_STATE"),one=atom(d,first),two=second?atom(d,second):xcb_atom_t{};if(!prop||!one||(second&&!two))return Status{Error::native_failure};xcb_client_message_event_t m{};m.response_type=XCB_CLIENT_MESSAGE;m.format=32;m.window=id;m.type=prop;m.data.data32[0]=mode;m.data.data32[1]=one;m.data.data32[2]=two;m.data.data32[3]=1;return checked(d,xcb_send_event_checked(d.c,0,d.screen->root,XCB_EVENT_MASK_SUBSTRUCTURE_REDIRECT|XCB_EVENT_MASK_SUBSTRUCTURE_NOTIFY,reinterpret_cast<const char*>(&m)));};
 switch(a){case WindowAction::move:{uint32_t data[]={static_cast<uint32_t>(v),static_cast<uint32_t>(b)};return checked(d,xcb_configure_window_checked(d.c,id,XCB_CONFIG_WINDOW_X|XCB_CONFIG_WINDOW_Y,data));}
 case WindowAction::raise:{uint32_t mode=XCB_STACK_MODE_ABOVE;return checked(d,xcb_configure_window_checked(d.c,id,XCB_CONFIG_WINDOW_STACK_MODE,&mode));}
 case WindowAction::fullscreen:return state("_NET_WM_STATE_FULLSCREEN",nullptr,v!=0);
 case WindowAction::maximize:return state("_NET_WM_STATE_MAXIMIZED_VERT","_NET_WM_STATE_MAXIMIZED_HORZ",1);
 case WindowAction::restore:return state("_NET_WM_STATE_MAXIMIZED_VERT","_NET_WM_STATE_MAXIMIZED_HORZ",0);
 case WindowAction::always_on_top:return state("_NET_WM_STATE_ABOVE",nullptr,v!=0);
 case WindowAction::minimize:{auto prop=atom(d,"WM_CHANGE_STATE");if(!prop)return {Error::native_failure};xcb_client_message_event_t m{};m.response_type=XCB_CLIENT_MESSAGE;m.format=32;m.window=id;m.type=prop;m.data.data32[0]=3;return checked(d,xcb_send_event_checked(d.c,0,d.screen->root,XCB_EVENT_MASK_SUBSTRUCTURE_REDIRECT|XCB_EVENT_MASK_SUBSTRUCTURE_NOTIFY,reinterpret_cast<const char*>(&m)));}
 case WindowAction::opacity:{auto prop=atom(d,"_NET_WM_WINDOW_OPACITY");uint32_t alpha=static_cast<uint32_t>((UINT64_C(0xffffffff)*v)/1000);if(!prop)return {Error::native_failure};return checked(d,xcb_change_property_checked(d.c,XCB_PROP_MODE_REPLACE,id,prop,XCB_ATOM_CARDINAL,32,1,&alpha));}
 default:return {Error::unsupported};}
}
}
