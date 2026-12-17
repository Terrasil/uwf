#include "native.hpp"
#include "shape_runs.hpp"
#include "xcb_raw.hpp"
#include <xcb/xcb.h>
#include <cstdlib>
#include <cstring>
#include <poll.h>
#include <cerrno>
#include <climits>
#if __has_include(<X11/extensions/randrproto.h>)
#include <X11/extensions/randrproto.h>
#endif
#include <xcb/xcbext.h>
#include <sys/uio.h>
#if __has_include(<X11/extensions/shapeproto.h>)
#include <xcb/xcbext.h>
#include <X11/Xmd.h>
#include <X11/extensions/shapeproto.h>
#include <sys/uio.h>
#endif
namespace uwf::detail {
namespace {
struct Offer {xcb_atom_t target{};std::size_t offset{},size{};};
struct Clipboard {xcb_window_t window{};xcb_atom_t selection{},targets{},property{},requested_target{},received_target{};Buffer<Offer,4> offers;Buffer<char,0> owned,received;bool owns{},pending{};Status result{Error::not_ready};};
const Offer* find_offer(const Clipboard& c,xcb_atom_t target) noexcept {for(const auto& o:c.offers.view())if(o.target==target)return &o;return nullptr;}
std::span<const char> payload(const Clipboard& c,const Offer& o) noexcept {return c.owned.view().subspan(o.offset,o.size);}
struct Xcb {
#if __has_include(<X11/extensions/XI2proto.h>)
XcbRaw* raw{};
#endif
xcb_window_t keyboard_grab{},pointer_grab{},relative_window{}; bool screensaver_inhibited{};std::uint8_t randr_event_base{};xcb_connection_t* c{};xcb_screen_t* screen{};xcb_atom_t protocols{},delete_window{},utf8{},net_name{};xcb_generic_event_t* queued{};Clipboard* clipboard{};};
Xcb& x(Platform& p){return *static_cast<Xcb*>(NativeOps::data(p));}
Status checked(Xcb& d,xcb_void_cookie_t cookie){auto* e=xcb_request_check(d.c,cookie);if(!e)return {};Status s{Error::native_failure,e->error_code};std::free(e);return s;}
// Direct SHAPE protocol: no libxcb-shape dependency or custom drawing.
Status mouse_passthrough(Xcb& d,xcb_window_t w,bool enabled) noexcept {
#if __has_include(<X11/extensions/shapeproto.h>)
    static xcb_extension_t extension{"SHAPE",0};
    const auto* ext=xcb_get_extension_data(d.c,&extension);if(!ext||!ext->present)return {Error::unsupported};
    auto send=[&](auto& q,unsigned char opcode,bool is_void){iovec v[4]{};v[2]={&q,sizeof(q)};v[3]={nullptr,(-sizeof(q))&3u};xcb_protocol_request_t req{2,&extension,opcode,static_cast<std::uint8_t>(is_void)};return xcb_send_request(d.c,XCB_REQUEST_CHECKED,v+2,&req);};
    xShapeQueryVersionReq query{};auto seq=send(query,X_ShapeQueryVersion,false);xcb_generic_error_t* error=nullptr;auto* reply=static_cast<xShapeQueryVersionReply*>(xcb_wait_for_reply(d.c,seq,&error));if(error){Status s{Error::native_failure,error->error_code};std::free(error);std::free(reply);return s;}if(!reply)return {Error::native_failure};bool supported=reply->majorVersion>1||(reply->majorVersion==1&&reply->minorVersion>=1);std::free(reply);if(!supported)return {Error::unsupported};
    if(enabled){xShapeRectanglesReq q{};q.op=ShapeSet;q.destKind=ShapeInput;q.dest=w;return checked(d,{send(q,X_ShapeRectangles,true)});} // empty input region
    xShapeMaskReq q{};q.op=ShapeSet;q.destKind=ShapeInput;q.dest=w;q.src=XCB_NONE;return checked(d,{send(q,X_ShapeMask,true)}); // restore default input shape
#else
    (void)d;(void)w;(void)enabled;return {Error::unsupported};
#endif
}
xcb_atom_t atom(Xcb& d,const char* s){auto c=xcb_intern_atom(d.c,0,static_cast<uint16_t>(std::strlen(s)),s);auto* r=xcb_intern_atom_reply(d.c,c,nullptr);if(!r)return XCB_ATOM_NONE;auto a=r->atom;std::free(r);return a;}
Status init_clipboard(Xcb& d){if(d.clipboard)return {};auto* c=new(std::nothrow) Clipboard;if(!c)return {Error::out_of_memory};c->selection=atom(d,"CLIPBOARD");c->targets=atom(d,"TARGETS");c->property=atom(d,"UWF_CLIPBOARD");if(!c->selection||!c->targets||!c->property){delete c;return {Error::native_failure};}c->window=xcb_generate_id(d.c);auto s=checked(d,xcb_create_window_checked(d.c,XCB_COPY_FROM_PARENT,c->window,d.screen->root,0,0,1,1,0,XCB_WINDOW_CLASS_INPUT_OUTPUT,d.screen->root_visual,0,nullptr));if(!s){delete c;return s;}d.clipboard=c;return {};}
void selection_request(Xcb& d,const xcb_selection_request_event_t& e){
 auto* c=d.clipboard;if(!c||e.owner!=c->window)return;
 xcb_selection_notify_event_t reply{};reply.response_type=XCB_SELECTION_NOTIFY;reply.time=e.time;reply.requestor=e.requestor;reply.selection=e.selection;reply.target=e.target;
 const auto property=e.property?e.property:e.target;
 if(c->owns&&e.selection==c->selection){
  if(e.target==c->targets){Buffer<xcb_atom_t,8> targets;bool ok=targets.push(c->targets);for(const auto& o:c->offers.view())ok=ok&&targets.push(o.target);if(ok&&checked(d,xcb_change_property_checked(d.c,XCB_PROP_MODE_REPLACE,e.requestor,property,XCB_ATOM_ATOM,32,static_cast<uint32_t>(targets.size()),targets.view().data())))reply.property=property;}
  else if(auto* o=find_offer(*c,e.target)){const auto bytes=payload(*c,*o);if(checked(d,xcb_change_property_checked(d.c,XCB_PROP_MODE_REPLACE,e.requestor,property,e.target,8,static_cast<uint32_t>(bytes.size()),bytes.data())))reply.property=property;}
 }
 (void)checked(d,xcb_send_event_checked(d.c,0,e.requestor,0,reinterpret_cast<const char*>(&reply)));
}
void selection_notify(Xcb& d,const xcb_selection_notify_event_t& e){auto* c=d.clipboard;if(!c||!c->pending||e.requestor!=c->window||e.selection!=c->selection)return;if(e.target!=c->requested_target)return;c->pending=false;c->received.clear();c->received_target=0;if(e.property!=c->property){c->result={Error::unsupported};return;}auto cookie=xcb_get_property(d.c,1,c->window,c->property,XCB_GET_PROPERTY_TYPE_ANY,0,UINT32_MAX);auto* r=xcb_get_property_reply(d.c,cookie,nullptr);if(!r){c->result={Error::native_failure};return;}if((c->requested_target==c->targets?(r->type!=XCB_ATOM_ATOM||r->format!=32):(r->type!=c->requested_target||r->format!=8))||r->bytes_after){c->result={Error::unsupported};(void)checked(d,xcb_delete_property_checked(d.c,c->window,c->property));}else {auto* bytes=static_cast<const char*>(xcb_get_property_value(r));auto size=static_cast<std::size_t>(xcb_get_property_value_length(r));c->result=c->received.assign({bytes,size})?Status{}:Status{Error::out_of_memory};if(c->result)c->received_target=c->requested_target;}std::free(r);}
}
namespace {
void subscribe_display_changes(Xcb& d) noexcept {
#if __has_include(<X11/extensions/randrproto.h>)
    static xcb_extension_t extension{"RANDR",0};auto* ext=xcb_get_extension_data(d.c,&extension);if(!ext||!ext->present)return;
    auto send=[&](auto& q,unsigned char opcode,bool is_void){iovec v[4]{};v[2]={&q,sizeof(q)};v[3]={nullptr,(-sizeof(q))&3u};xcb_protocol_request_t req{2,&extension,opcode,static_cast<std::uint8_t>(is_void)};return xcb_send_request(d.c,XCB_REQUEST_CHECKED,v+2,&req);};
    xRRQueryVersionReq v{};v.majorVersion=1;v.minorVersion=2;auto* reply=static_cast<xRRQueryVersionReply*>(xcb_wait_for_reply(d.c,send(v,X_RRQueryVersion,false),nullptr));if(!reply)return;bool ok=reply->majorVersion>1||(reply->majorVersion==1&&reply->minorVersion>=2);std::free(reply);if(!ok)return;
    xRRSelectInputReq q{};q.window=d.screen->root;q.enable=RRScreenChangeNotifyMask|RRCrtcChangeNotifyMask|RROutputChangeNotifyMask|RROutputPropertyNotifyMask;if(checked(d,{send(q,X_RRSelectInput,true)}))d.randr_event_base=ext->first_event;
#else
    (void)d;
#endif
}
}
Status NativeOps::init(Platform& p) noexcept {auto* d=new(std::nothrow) Xcb;if(!d)return {Error::out_of_memory};int n=0;d->c=xcb_connect(nullptr,&n);auto err=xcb_connection_has_error(d->c);if(err){xcb_disconnect(d->c);delete d;return {Error::native_failure,err};}auto it=xcb_setup_roots_iterator(xcb_get_setup(d->c));while(n--&&it.rem)xcb_screen_next(&it);if(!it.rem){xcb_disconnect(d->c);delete d;return {Error::native_failure};}d->screen=it.data;d->protocols=atom(*d,"WM_PROTOCOLS");d->delete_window=atom(*d,"WM_DELETE_WINDOW");d->utf8=atom(*d,"UTF8_STRING");d->net_name=atom(*d,"_NET_WM_NAME");if(!d->protocols||!d->delete_window||!d->utf8||!d->net_name){xcb_disconnect(d->c);delete d;return {Error::native_failure};}if(config(p).raw_mouse||config(p).raw_keyboard){
#if __has_include(<X11/extensions/XI2proto.h>)
    d->raw=new(std::nothrow) XcbRaw;if(!d->raw){xcb_disconnect(d->c);delete d;return {Error::out_of_memory};}if(auto s=d->raw->init(d->c,d->screen->root,config(p));!s){delete d->raw;xcb_disconnect(d->c);delete d;return s;}
#else
    xcb_disconnect(d->c);delete d;return {Error::unsupported};
#endif
}subscribe_display_changes(*d);data(p)=d;return {};}
void NativeOps::shutdown(Platform& p) noexcept {auto* d=static_cast<Xcb*>(data(p));delete d->clipboard;
#if __has_include(<X11/extensions/XI2proto.h>)
delete d->raw;
#endif
std::free(d->queued);xcb_disconnect(d->c);delete d;data(p)=nullptr;}
Result<std::uintptr_t> NativeOps::create(Platform& p,Window,const WindowDesc& desc) noexcept {auto& d=x(p);auto w=xcb_generate_id(d.c);uint32_t values[]={d.screen->black_pixel,XCB_EVENT_MASK_STRUCTURE_NOTIFY|XCB_EVENT_MASK_FOCUS_CHANGE|XCB_EVENT_MASK_KEY_PRESS|XCB_EVENT_MASK_KEY_RELEASE|XCB_EVENT_MASK_BUTTON_PRESS|XCB_EVENT_MASK_BUTTON_RELEASE|XCB_EVENT_MASK_POINTER_MOTION|XCB_EVENT_MASK_EXPOSURE|XCB_EVENT_MASK_ENTER_WINDOW|XCB_EVENT_MASK_LEAVE_WINDOW};auto s=checked(d,xcb_create_window_checked(d.c,XCB_COPY_FROM_PARENT,w,d.screen->root,0,0,static_cast<uint16_t>(desc.width),static_cast<uint16_t>(desc.height),0,XCB_WINDOW_CLASS_INPUT_OUTPUT,d.screen->root_visual,XCB_CW_BACK_PIXEL|XCB_CW_EVENT_MASK,values));if(!s)return std::unexpected(s);
    s=checked(d,xcb_change_property_checked(d.c,XCB_PROP_MODE_REPLACE,w,d.protocols,XCB_ATOM_ATOM,32,1,&d.delete_window));if(s)s=title(p,w,desc.title);
    if(s&&!desc.resizable){uint32_t hints[18]{};hints[0]=(1u<<4)|(1u<<5);hints[5]=hints[7]=desc.width;hints[6]=hints[8]=desc.height;s=checked(d,xcb_change_property_checked(d.c,XCB_PROP_MODE_REPLACE,w,XCB_ATOM_WM_NORMAL_HINTS,XCB_ATOM_WM_SIZE_HINTS,32,18,hints));}
    if(s&&desc.visible)s=show(p,w,true);if(!s){xcb_destroy_window(d.c,w);xcb_flush(d.c);return std::unexpected(s);}return w;}
Status NativeOps::destroy(Platform& p,std::uintptr_t w) noexcept {auto& d=x(p);if(d.keyboard_grab==w){(void)grab_keyboard(p,w,false);}if(d.pointer_grab==w){(void)checked(d,xcb_ungrab_pointer_checked(d.c,XCB_CURRENT_TIME));d.pointer_grab=0;}
#if __has_include(<X11/extensions/XI2proto.h>)
if(d.raw&&d.raw->focused==lookup(p,w))d.raw->focused=0;
#endif
return checked(d,xcb_destroy_window_checked(d.c,static_cast<xcb_window_t>(w)));}
Status NativeOps::resize(Platform& p,std::uintptr_t w,std::uint32_t a,std::uint32_t b) noexcept {auto& d=x(p);if(auto* r=record(p,w);r&&!r->native_resizable){std::uint32_t hints[18]{};hints[0]=(1u<<4)|(1u<<5);hints[5]=hints[7]=a;hints[6]=hints[8]=b;auto s=checked(d,xcb_change_property_checked(d.c,XCB_PROP_MODE_REPLACE,w,XCB_ATOM_WM_NORMAL_HINTS,XCB_ATOM_WM_SIZE_HINTS,32,18,hints));if(!s)return s;}uint32_t v[]={a,b};return checked(d,xcb_configure_window_checked(d.c,static_cast<xcb_window_t>(w),XCB_CONFIG_WINDOW_WIDTH|XCB_CONFIG_WINDOW_HEIGHT,v));}
Status NativeOps::show(Platform& p,std::uintptr_t w,bool b) noexcept {auto& d=x(p);return checked(d,b?xcb_map_window_checked(d.c,static_cast<xcb_window_t>(w)):xcb_unmap_window_checked(d.c,static_cast<xcb_window_t>(w)));}
Status NativeOps::title(Platform& p,std::uintptr_t w,std::string_view t) noexcept {auto& d=x(p);if(t.size()>UINT32_MAX)return {Error::invalid_argument};return checked(d,xcb_change_property_checked(d.c,XCB_PROP_MODE_REPLACE,static_cast<xcb_window_t>(w),d.net_name,d.utf8,8,static_cast<uint32_t>(t.size()),t.data()));}
void* NativeOps::connection(Platform& p) noexcept{return x(p).c;}
Status NativeOps::poll(Platform& p) noexcept {auto& d=x(p);while(auto* e=d.queued?std::exchange(d.queued,nullptr):xcb_poll_for_event(d.c)){auto type=e->response_type&0x7f;Event v{};xcb_window_t w{};bool send=true;switch(type){
case 0:{auto* a=reinterpret_cast<xcb_generic_error_t*>(e);auto s=Status{Error::native_failure,a->error_code};std::free(e);return s;}
case XCB_SELECTION_REQUEST:selection_request(d,*reinterpret_cast<xcb_selection_request_event_t*>(e));send=false;break;
case XCB_SELECTION_NOTIFY:selection_notify(d,*reinterpret_cast<xcb_selection_notify_event_t*>(e));send=false;break;
case XCB_SELECTION_CLEAR:{auto* a=reinterpret_cast<xcb_selection_clear_event_t*>(e);if(d.clipboard&&a->owner==d.clipboard->window&&a->selection==d.clipboard->selection){d.clipboard->owns=false;d.clipboard->result={Error::not_ready};}send=false;break;}
#if __has_include(<X11/extensions/XI2proto.h>)
case XCB_GE_GENERIC:if(d.raw)d.raw->event(p,d.c,e);send=false;break;
#endif
case XCB_CLIENT_MESSAGE:{auto* a=reinterpret_cast<xcb_client_message_event_t*>(e);w=a->window;v.type=EventType::close_requested;send=a->type==d.protocols&&a->format==32&&a->data.data32[0]==d.delete_window;break;}
case XCB_CONFIGURE_NOTIFY:{auto* a=reinterpret_cast<xcb_configure_notify_event_t*>(e);w=a->window;v.window=lookup(p,w);if(v.window){auto* r=record(p,w);v.a=a->width;v.b=a->height;if(r&&(r->state.width!=a->width||r->state.height!=a->height)){v.type=EventType::resized;event(p,v);}if(r&&(r->state.pixel_width!=a->width||r->state.pixel_height!=a->height)){v.type=EventType::pixel_resized;event(p,v);}v.type=EventType::moved;v.a=a->x;v.b=a->y;if(r&&r->state.x==v.a&&r->state.y==v.b)send=false;}break;}
case XCB_FOCUS_IN:case XCB_FOCUS_OUT:{auto* a=reinterpret_cast<xcb_focus_in_event_t*>(e);w=a->event;
if(a->mode==XCB_NOTIFY_MODE_GRAB||a->mode==XCB_NOTIFY_MODE_UNGRAB){send=false;break;}
if(type==XCB_FOCUS_OUT&&d.relative_window==w){auto s=relative(p,w,false);if(!s)p.report_async({s,lookup(p,w),AsyncSource::native_event,{},EventType::focus_lost});}
#if __has_include(<X11/extensions/XI2proto.h>)
if(d.raw){auto id=lookup(p,w);if(type==XCB_FOCUS_IN)d.raw->focused=id;else if(d.raw->focused==id)d.raw->focused=0;}
#endif
v.type=type==XCB_FOCUS_IN?EventType::focus_gained:EventType::focus_lost;break;}
case XCB_KEY_PRESS:case XCB_KEY_RELEASE:{auto* a=reinterpret_cast<xcb_key_press_event_t*>(e);w=a->event;v.type=type==XCB_KEY_PRESS?EventType::key_down:EventType::key_up;v.native=a->detail;v.code=static_cast<unsigned>(key_from_xcb(a->detail));break;}
case XCB_BUTTON_PRESS:case XCB_BUTTON_RELEASE:{auto* a=reinterpret_cast<xcb_button_press_event_t*>(e);w=a->event;if(a->detail>=4&&a->detail<=7){send=type==XCB_BUTTON_PRESS;v.type=EventType::scroll;if(a->detail<=5)v.b=a->detail==4?120:-120;else v.a=a->detail==6?-120:120;}else{v.type=type==XCB_BUTTON_PRESS?EventType::mouse_down:EventType::mouse_up;v.native=a->detail;v.code=a->detail<=3?a->detail-1:a->detail>=8?a->detail-5:0;v.a=a->event_x;v.b=a->event_y;}break;}
case XCB_EXPOSE:{auto* a=reinterpret_cast<xcb_expose_event_t*>(e);w=a->window;v.type=EventType::exposed;break;}
case XCB_MAP_NOTIFY:case XCB_UNMAP_NOTIFY:{auto* a=reinterpret_cast<xcb_map_notify_event_t*>(e);w=a->window;if(type==XCB_UNMAP_NOTIFY){if(d.keyboard_grab==w)d.keyboard_grab=0;if(d.pointer_grab==w)d.pointer_grab=0;if(d.relative_window==w){auto s=relative(p,w,false);if(!s)p.report_async({s,lookup(p,w),AsyncSource::native_event,{},EventType::hidden});}}v.type=type==XCB_MAP_NOTIFY?EventType::shown:EventType::hidden;break;}
case XCB_ENTER_NOTIFY:case XCB_LEAVE_NOTIFY:{auto* a=reinterpret_cast<xcb_enter_notify_event_t*>(e);w=a->event;v.type=type==XCB_ENTER_NOTIFY?EventType::mouse_enter:EventType::mouse_leave;break;}
case XCB_MOTION_NOTIFY:{auto* a=reinterpret_cast<xcb_motion_notify_event_t*>(e);w=a->event;v.type=EventType::mouse_move;v.a=a->event_x;v.b=a->event_y;break;}
default:if(d.randr_event_base&&(type==d.randr_event_base||type==d.randr_event_base+1)){for(auto& r:p.windows_.view())event(p,{EventType::display_changed,r.state.id});}send=false;break;}
if(send&&(v.window=lookup(p,w)))event(p,v);std::free(e);}
if(auto err=xcb_connection_has_error(d.c))return {Error::native_failure,err};return {};}
}

namespace uwf::detail {
Status NativeOps::wait(Platform& p,std::uint32_t ms) noexcept {auto& d=x(p);if(d.queued)return {};d.queued=xcb_poll_for_queued_event(d.c);if(d.queued)return {};if(xcb_flush(d.c)<=0&&xcb_connection_has_error(d.c))return {Error::native_failure,xcb_connection_has_error(d.c)};return wait_fd(p,xcb_get_file_descriptor(d.c),POLLIN,ms);}
Status NativeOps::action(Platform& p,std::uintptr_t w,WindowAction a,std::int32_t v,std::int32_t b) noexcept {auto& d=x(p);auto id=static_cast<xcb_window_t>(w);
 auto state=[&](const char* first,const char* second,int mode){auto prop=atom(d,"_NET_WM_STATE"),one=atom(d,first),two=second?atom(d,second):xcb_atom_t{};if(!prop||!one||(second&&!two))return Status{Error::native_failure};xcb_client_message_event_t m{};m.response_type=XCB_CLIENT_MESSAGE;m.format=32;m.window=id;m.type=prop;m.data.data32[0]=mode;m.data.data32[1]=one;m.data.data32[2]=two;m.data.data32[3]=1;return checked(d,xcb_send_event_checked(d.c,0,d.screen->root,XCB_EVENT_MASK_SUBSTRUCTURE_REDIRECT|XCB_EVENT_MASK_SUBSTRUCTURE_NOTIFY,reinterpret_cast<const char*>(&m)));};
 switch(a){case WindowAction::mouse_passthrough:return mouse_passthrough(d,id,v!=0);case WindowAction::focus:return checked(d,xcb_set_input_focus_checked(d.c,XCB_INPUT_FOCUS_PARENT,id,XCB_CURRENT_TIME));case WindowAction::mouse_confine:case WindowAction::mouse_capture:{if(d.relative_window)return {Error::invalid_argument};if(!v){if(d.pointer_grab!=id)return {};auto status=checked(d,xcb_ungrab_pointer_checked(d.c,XCB_CURRENT_TIME));if(status)d.pointer_grab=0;return status;}if(d.pointer_grab&&d.pointer_grab!=id)return {Error::invalid_argument};auto cookie=xcb_grab_pointer(d.c,0,id,XCB_EVENT_MASK_BUTTON_PRESS|XCB_EVENT_MASK_BUTTON_RELEASE|XCB_EVENT_MASK_POINTER_MOTION,XCB_GRAB_MODE_ASYNC,XCB_GRAB_MODE_ASYNC,a==WindowAction::mouse_confine?id:XCB_NONE,XCB_NONE,XCB_CURRENT_TIME);auto* reply=xcb_grab_pointer_reply(d.c,cookie,nullptr);if(!reply)return {Error::native_failure};auto code=reply->status;std::free(reply);if(code!=XCB_GRAB_STATUS_SUCCESS)return {Error::native_failure,code};d.pointer_grab=id;return {};}case WindowAction::move:{uint32_t data[]={static_cast<uint32_t>(v),static_cast<uint32_t>(b)};return checked(d,xcb_configure_window_checked(d.c,id,XCB_CONFIG_WINDOW_X|XCB_CONFIG_WINDOW_Y,data));}
 case WindowAction::bordered:{auto prop=atom(d,"_MOTIF_WM_HINTS");if(!prop)return {Error::native_failure};std::uint32_t hints[5]={2,0,v?1u:0u,0,0};auto s=checked(d,xcb_change_property_checked(d.c,XCB_PROP_MODE_REPLACE,id,prop,prop,32,5,hints));if(s)if(auto* r=record(p,w))r->native_bordered=v!=0;return s;}
 case WindowAction::resizable:{auto* r=record(p,w);if(!r)return {Error::invalid_window};const auto previous=r->native_resizable;r->native_resizable=v!=0;auto s=limits(p,w,r->limits);if(!s)r->native_resizable=previous;return s;}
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

namespace uwf::detail {
Status NativeOps::icon(Platform& p,std::uintptr_t w,ImageView img) noexcept {
 auto& d=x(p);auto prop=atom(d,"_NET_WM_ICON");if(!prop)return {Error::native_failure};
 auto n=img.pixels.size();if(n+2>xcb_get_maximum_request_length(d.c)-8)return {Error::invalid_argument};
 auto* data=new(std::nothrow) uint32_t[n+2];if(!data)return {Error::out_of_memory};data[0]=img.width;data[1]=img.height;std::copy(img.pixels.begin(),img.pixels.end(),data+2);
 auto s=checked(d,xcb_change_property_checked(d.c,XCB_PROP_MODE_REPLACE,w,prop,XCB_ATOM_CARDINAL,32,n+2,data));delete[] data;return s;
}
namespace {
Status install_cursor(Xcb& d,xcb_window_t w,xcb_cursor_t c){auto s=checked(d,xcb_change_window_attributes_checked(d.c,w,XCB_CW_CURSOR,&c));xcb_free_cursor(d.c,c);xcb_flush(d.c);return s;}
}
Status NativeOps::cursor(Platform& p,std::uintptr_t w,SystemCursor c) noexcept {
 auto& d=x(p);auto id=xcb_generate_id(d.c);Status s;
 if(c==SystemCursor::hidden){auto pix=xcb_generate_id(d.c),gc=xcb_generate_id(d.c);s=checked(d,xcb_create_pixmap_checked(d.c,1,pix,w,1,1));if(!s)return s;uint32_t zero=0;s=checked(d,xcb_create_gc_checked(d.c,gc,pix,XCB_GC_FOREGROUND,&zero));if(s){xcb_rectangle_t rect{0,0,1,1};s=checked(d,xcb_poly_fill_rectangle_checked(d.c,pix,gc,1,&rect));if(s)s=checked(d,xcb_create_cursor_checked(d.c,id,pix,pix,0,0,0,0,0,0,0,0));xcb_free_gc(d.c,gc);}xcb_free_pixmap(d.c,pix);}
 else {constexpr uint16_t glyph[]={68,152,150,34,60,108,116,14,12,52,0};auto f=xcb_generate_id(d.c);s=checked(d,xcb_open_font_checked(d.c,f,6,"cursor"));if(!s)return s;auto g=glyph[static_cast<unsigned>(c)];s=checked(d,xcb_create_glyph_cursor_checked(d.c,id,f,f,g,g+1,0,0,0,65535,65535,65535));xcb_close_font(d.c,f);}
 return s?install_cursor(d,w,id):s;
}
Status NativeOps::cursor(Platform& p,std::uintptr_t w,ImageView img,std::uint32_t xhot,std::uint32_t yhot) noexcept {
 // Core X11 monochrome cursor fallback. Alpha threshold and luminance are explicit;
 // ARGB cursors require the Render extension and are not implemented here.
 auto& d=x(p);auto shape=xcb_generate_id(d.c),mask=xcb_generate_id(d.c),gc=xcb_generate_id(d.c),id=xcb_generate_id(d.c);auto s=checked(d,xcb_create_pixmap_checked(d.c,1,shape,w,img.width,img.height));if(!s)return s;
 s=checked(d,xcb_create_pixmap_checked(d.c,1,mask,w,img.width,img.height));if(!s){xcb_free_pixmap(d.c,shape);return s;}
 uint32_t zero=0;s=checked(d,xcb_create_gc_checked(d.c,gc,shape,XCB_GC_FOREGROUND,&zero));if(s){xcb_rectangle_t all{0,0,static_cast<uint16_t>(img.width),static_cast<uint16_t>(img.height)};xcb_poly_fill_rectangle(d.c,shape,gc,1,&all);xcb_poly_fill_rectangle(d.c,mask,gc,1,&all);uint32_t one=1;xcb_change_gc(d.c,gc,XCB_GC_FOREGROUND,&one);
 for(unsigned pass=0;pass<2;++pass){auto dest=pass?shape:mask;std::array<xcb_rectangle_t,256> rects{};unsigned used=0;for(unsigned y=0;y<img.height;++y){unsigned x=0;auto set=[&](unsigned x){auto v=img.pixels[std::size_t(y)*img.width+x];return (v>>24)>=128&&(!pass||(((v>>16)&255)*299+((v>>8)&255)*587+(v&255)*114)<128000);};while(x<img.width){if(!set(x)){++x;continue;}unsigned first=x++;while(x<img.width&&set(x))++x;rects[used++]={static_cast<int16_t>(first),static_cast<int16_t>(y),static_cast<uint16_t>(x-first),1};if(used==rects.size()){xcb_poly_fill_rectangle(d.c,dest,gc,used,rects.data());used=0;}}}if(used)xcb_poly_fill_rectangle(d.c,dest,gc,used,rects.data());}
 s=checked(d,xcb_create_cursor_checked(d.c,id,shape,mask,0,0,0,65535,65535,65535,xhot,yhot));xcb_free_gc(d.c,gc);}
 xcb_free_pixmap(d.c,mask);xcb_free_pixmap(d.c,shape);return s?install_cursor(d,w,id):s;
}
Status NativeOps::flash(Platform& p,std::uintptr_t w,Attention a) noexcept {auto& d=x(p);auto prop=atom(d,"_NET_WM_STATE"),attention=atom(d,"_NET_WM_STATE_DEMANDS_ATTENTION");if(!prop||!attention)return {Error::native_failure};xcb_client_message_event_t m{};m.response_type=XCB_CLIENT_MESSAGE;m.format=32;m.window=w;m.type=prop;m.data.data32[0]=a==Attention::cancel?0:1;m.data.data32[1]=attention;m.data.data32[3]=1;return checked(d,xcb_send_event_checked(d.c,0,d.screen->root,XCB_EVENT_MASK_SUBSTRUCTURE_REDIRECT|XCB_EVENT_MASK_SUBSTRUCTURE_NOTIFY,reinterpret_cast<const char*>(&m)));}
Status NativeOps::limits(Platform& p,std::uintptr_t w,SizeLimits l) noexcept {
 auto& d=x(p);auto* r=record(p,w);if(r&&!r->native_resizable)l={r->state.width,r->state.height,r->state.width,r->state.height};uint32_t hints[18]{};
 if(l.min_width||l.min_height){hints[0]|=1u<<4;hints[5]=l.min_width;hints[6]=l.min_height;}
 if(l.max_width||l.max_height){hints[0]|=1u<<5;hints[7]=l.max_width?l.max_width:32767;hints[8]=l.max_height?l.max_height:32767;}
 if(r&&r->native_resizable&&(r->aspect.minimum.width||r->aspect.maximum.width)){auto a=r->aspect;hints[0]|=1u<<7;hints[11]=a.minimum.width?a.minimum.width:1;hints[12]=a.minimum.height?a.minimum.height:INT32_MAX;hints[13]=a.maximum.width?a.maximum.width:INT32_MAX;hints[14]=a.maximum.height?a.maximum.height:1;}
 return checked(d,xcb_change_property_checked(d.c,XCB_PROP_MODE_REPLACE,w,XCB_ATOM_WM_NORMAL_HINTS,XCB_ATOM_WM_SIZE_HINTS,32,18,hints));
}
Status NativeOps::relative(Platform& p,std::uintptr_t window,bool enabled) noexcept {
 auto& d=x(p);auto* r=record(p,window);if(!r)return {Error::invalid_window};const auto w=static_cast<xcb_window_t>(window);
 if(!enabled){if(d.relative_window!=w){r->relative_active=false;return {};}auto s=checked(d,xcb_ungrab_pointer_checked(d.c,XCB_CURRENT_TIME));if(s){d.relative_window=0;r->relative_active=false;}return s;}
#if __has_include(<X11/extensions/XI2proto.h>)
 if(!d.raw||!config(p).raw_mouse)return {Error::unsupported};if(d.pointer_grab||d.relative_window)return {Error::invalid_argument};
 auto* focus=xcb_get_input_focus_reply(d.c,xcb_get_input_focus(d.c),nullptr);if(!focus)return {Error::native_failure};const bool focused=focus->focus==w;std::free(focus);if(!focused)return {Error::not_ready};
 // A grab-owned invisible cursor preserves the user-set window cursor underneath.
 auto pix=xcb_generate_id(d.c),gc=xcb_generate_id(d.c),cursor=xcb_generate_id(d.c);
 auto status=checked(d,xcb_create_pixmap_checked(d.c,1,pix,w,1,1));if(!status)return status;uint32_t zero=0;
 status=checked(d,xcb_create_gc_checked(d.c,gc,pix,XCB_GC_FOREGROUND,&zero));if(status){xcb_rectangle_t rect{0,0,1,1};status=checked(d,xcb_poly_fill_rectangle_checked(d.c,pix,gc,1,&rect));if(status)status=checked(d,xcb_create_cursor_checked(d.c,cursor,pix,pix,0,0,0,0,0,0,0,0));xcb_free_gc(d.c,gc);}xcb_free_pixmap(d.c,pix);if(!status)return status;
 auto cookie=xcb_grab_pointer(d.c,0,w,XCB_EVENT_MASK_BUTTON_PRESS|XCB_EVENT_MASK_BUTTON_RELEASE|XCB_EVENT_MASK_POINTER_MOTION,XCB_GRAB_MODE_ASYNC,XCB_GRAB_MODE_ASYNC,w,cursor,XCB_CURRENT_TIME);auto* reply=xcb_grab_pointer_reply(d.c,cookie,nullptr);xcb_free_cursor(d.c,cursor);xcb_flush(d.c);if(!reply)return {Error::native_failure};auto code=reply->status;std::free(reply);if(code!=XCB_GRAB_STATUS_SUCCESS)return {Error::native_failure,code};
 d.relative_window=w;r->relative_active=true;d.raw->focused=lookup(p,w);return {};
#else
 return {Error::unsupported};
#endif
}
Result<GlobalPointer> NativeOps::global_pointer(Platform& p) noexcept {auto& d=x(p);auto* reply=xcb_query_pointer_reply(d.c,xcb_query_pointer(d.c,d.screen->root),nullptr);if(!reply)return std::unexpected(Status{Error::native_failure});if(!reply->same_screen){std::free(reply);return std::unexpected(Status{Error::unsupported});}GlobalPointer s{reply->root_x,reply->root_y,0,7};if(reply->mask&XCB_BUTTON_MASK_1)s.buttons|=1;if(reply->mask&XCB_BUTTON_MASK_2)s.buttons|=2;if(reply->mask&XCB_BUTTON_MASK_3)s.buttons|=4;std::free(reply);return s;}
Status NativeOps::warp_global(Platform& p,std::int32_t a,std::int32_t b) noexcept {if(a<INT16_MIN||a>INT16_MAX||b<INT16_MIN||b>INT16_MAX)return {Error::invalid_argument};auto& d=x(p);return checked(d,xcb_warp_pointer_checked(d.c,XCB_NONE,d.screen->root,0,0,0,0,a,b));}
Status NativeOps::warp(Platform& p,std::uintptr_t w,std::int32_t a,std::int32_t b) noexcept {if(a<INT16_MIN||a>INT16_MAX||b<INT16_MIN||b>INT16_MAX)return {Error::invalid_argument};auto& d=x(p);return checked(d,xcb_warp_pointer_checked(d.c,XCB_NONE,w,0,0,0,0,a,b));}
}

namespace uwf::detail {
Status randr_displays(xcb_connection_t*,xcb_screen_t*,DisplayVisitor,void*) noexcept;
Status randr_modes(xcb_connection_t*,xcb_screen_t*,std::uintptr_t,ModeVisitor,void*) noexcept;
Status NativeOps::displays(Platform& p,DisplayVisitor cb,void* context) noexcept {
 auto& d=x(p);if(auto s=randr_displays(d.c,d.screen,cb,context);s||s.code!=Error::unsupported)return s;auto screens=xcb_setup_roots_iterator(xcb_get_setup(d.c));for(;screens.rem;xcb_screen_next(&screens)){auto* s=screens.data;DisplayInfo info{};info.id=s->root;info.bounds={0,0,s->width_in_pixels,s->height_in_pixels};info.pixel_width=s->width_in_pixels;info.pixel_height=s->height_in_pixels;info.primary=s==d.screen;if(!cb(context,info))break;}return {};
}
Status NativeOps::modes(Platform& p,std::uintptr_t id,ModeVisitor cb,void* context) noexcept {auto& d=x(p);return randr_modes(d.c,d.screen,id,cb,context);}
Result<WindowMetrics> NativeOps::metrics(Platform& p,std::uintptr_t n) noexcept {
 auto& d=x(p);auto id=static_cast<xcb_window_t>(n);auto geometry=xcb_get_geometry(d.c,id);auto translate=xcb_translate_coordinates(d.c,id,d.screen->root,0,0);auto* g=xcb_get_geometry_reply(d.c,geometry,nullptr);auto* t=xcb_translate_coordinates_reply(d.c,translate,nullptr);if(!g||!t){std::free(g);std::free(t);return std::unexpected(Status{Error::native_failure});}
 Rect client{t->dst_x,t->dst_y,g->width,g->height};std::free(g);std::free(t);Rect frame=client;
 // EWMH frame extents are optional. Without a WM, the client is the frame.
 auto a=atom(d,"_NET_FRAME_EXTENTS");if(a){auto cookie=xcb_get_property(d.c,0,id,a,XCB_ATOM_CARDINAL,0,4);auto* r=xcb_get_property_reply(d.c,cookie,nullptr);if(r&&r->format==32&&xcb_get_property_value_length(r)==16){auto* v=static_cast<const uint32_t*>(xcb_get_property_value(r));if(std::max({v[0],v[1],v[2],v[3]})<=32767){frame.x-=static_cast<int>(v[0]);frame.y-=static_cast<int>(v[2]);frame.width+=v[0]+v[1];frame.height+=v[2]+v[3];}}std::free(r);}
 return WindowMetrics{client,frame,0};
}
}

namespace uwf::detail {
namespace {
xcb_atom_t mime_atom(Xcb& d,std::string_view m) noexcept;
Status offer_formats(Xcb& d,std::span<const ClipboardFormat> formats) noexcept {
 if(auto s=init_clipboard(d);!s)return s;auto& c=*d.clipboard;if(c.pending)return {Error::not_ready};
 const auto max=static_cast<std::uint64_t>(xcb_get_maximum_request_length(d.c))*4;
 if(max<32||formats.size()>UINT32_MAX-1||formats.size()+1>(max-32)/4)return {Error::unsupported};
 Buffer<Offer,4> offers;std::size_t total=0;
 if(!offers.reserve(formats.size()))return {Error::out_of_memory};
 for(auto f:formats){const auto target=mime_atom(d,f.mime);if(!target||target==c.targets||f.bytes.size()>max-32||f.bytes.size()>UINT32_MAX)return {Error::unsupported};for(auto o:offers.view())if(o.target==target)return {Error::invalid_argument};if(f.bytes.size()>static_cast<std::size_t>(PTRDIFF_MAX)-total)return {Error::out_of_memory};if(!offers.push({target,total,f.bytes.size()}))return {Error::out_of_memory};total+=f.bytes.size();}
 Buffer<char,0> bytes;if(!bytes.reserve(total))return {Error::out_of_memory};
 // Build a contiguous cold-path payload; the selection event uses a direct span.
 for(auto f:formats)if(!bytes.append({reinterpret_cast<const char*>(f.bytes.data()),f.bytes.size()}))return {Error::out_of_memory};
 if(auto s=checked(d,xcb_set_selection_owner_checked(d.c,c.window,c.selection,XCB_CURRENT_TIME));!s)return s;
 auto* reply=xcb_get_selection_owner_reply(d.c,xcb_get_selection_owner(d.c,c.selection),nullptr);if(!reply)return {Error::native_failure};c.owns=reply->owner==c.window;std::free(reply);if(!c.owns)return {Error::native_failure};
 c.offers.swap(offers);c.owned.swap(bytes);return {};
}
Status request(Xcb& d,xcb_atom_t target) noexcept {if(!target)return {Error::unsupported};if(auto s=init_clipboard(d);!s)return s;auto& c=*d.clipboard;if(c.pending)return {Error::not_ready};auto* owner=xcb_get_selection_owner_reply(d.c,xcb_get_selection_owner(d.c,c.selection),nullptr);if(!owner)return {Error::native_failure};auto id=owner->owner;std::free(owner);c.owns=id==c.window;if(c.owns)return target==c.targets||find_offer(c,target)?Status{}:Status{Error::unsupported};c.received.clear();c.received_target=0;c.result={Error::not_ready};if(!id){c.result={Error::native_failure};return c.result;}c.requested_target=target;auto s=checked(d,xcb_convert_selection_checked(d.c,c.window,c.selection,target,c.property,XCB_CURRENT_TIME));if(s)c.pending=true;return s;}
Result<std::size_t> read_data(Xcb& d,xcb_atom_t target,std::span<char> dest) noexcept {if(!d.clipboard)return std::unexpected(Status{Error::not_ready});auto& c=*d.clipboard;if(!c.owns&&!c.result)return std::unexpected(c.result);const auto* o=c.owns?find_offer(c,target):nullptr;if(c.owns?!o:c.received_target!=target)return std::unexpected(Status{Error::unsupported});std::span<const char> src=c.owns?payload(c,*o):c.received.view();if(!dest.empty()){if(dest.size()<src.size())return std::unexpected(Status{Error::buffer_too_small,static_cast<std::int64_t>(src.size())});if(!src.empty())std::copy(src.begin(),src.end(),dest.begin());}return src.size();}
xcb_atom_t mime_atom(Xcb& d,std::string_view m) noexcept {if(m=="text/plain;charset=utf-8"||m=="text/plain")return d.utf8;auto* r=xcb_intern_atom_reply(d.c,xcb_intern_atom(d.c,0,static_cast<uint16_t>(m.size()),m.data()),nullptr);if(!r)return 0;auto a=r->atom;std::free(r);return a;}
}
Status NativeOps::set_clipboard(Platform& p,std::string_view text) noexcept {ClipboardFormat f{"text/plain;charset=utf-8",std::as_bytes(std::span{text.data(),text.size()})};return set_formats(p,{&f,1});}
Status NativeOps::request_clipboard(Platform& p) noexcept {auto& d=x(p);return request(d,d.utf8);}
Result<std::size_t> NativeOps::clipboard(Platform& p,std::span<char> dest) noexcept {auto& d=x(p);return read_data(d,d.utf8,dest);}
Status NativeOps::set_formats(Platform& p,std::span<const ClipboardFormat> formats) noexcept {return offer_formats(x(p),formats);}
Status NativeOps::set_data(Platform& p,std::string_view m,std::span<const std::byte> b) noexcept {ClipboardFormat f{m,b};return set_formats(p,{&f,1});}
Status NativeOps::request_data(Platform& p,std::string_view m) noexcept {auto& d=x(p);return request(d,mime_atom(d,m));}
Result<std::size_t> NativeOps::get_data(Platform& p,std::string_view m,std::span<std::byte> b) noexcept {auto& d=x(p);return read_data(d,mime_atom(d,m),{reinterpret_cast<char*>(b.data()),b.size()});}

}

namespace uwf::detail {
Result<DisplayCapabilities> randr_caps(xcb_connection_t*,xcb_screen_t*,std::uintptr_t) noexcept;
Status randr_set_mode(xcb_connection_t*,xcb_screen_t*,std::uintptr_t,const DisplayMode&) noexcept;
Result<DisplayCapabilities> NativeOps::display_caps(Platform& p,std::uintptr_t id) noexcept {auto& d=x(p);return randr_caps(d.c,d.screen,id);}
Status NativeOps::change_mode(Platform& p,std::uintptr_t id,const DisplayMode& mode) noexcept {auto& d=x(p);return randr_set_mode(d.c,d.screen,id,mode);}
}

namespace uwf::detail {
Status NativeOps::aspect(Platform& p,std::uintptr_t w,AspectLimits a) noexcept {auto* r=record(p,w);if(!r)return {Error::invalid_window};auto old=r->aspect;r->aspect=a;auto s=limits(p,w,r->limits);if(!s)r->aspect=old;return s;}
Status NativeOps::transient(Platform& p,std::uintptr_t w,std::uintptr_t parent) noexcept {auto& d=x(p);auto id=static_cast<xcb_window_t>(parent);return parent?checked(d,xcb_change_property_checked(d.c,XCB_PROP_MODE_REPLACE,w,XCB_ATOM_WM_TRANSIENT_FOR,XCB_ATOM_WINDOW,32,1,&id)):checked(d,xcb_delete_property_checked(d.c,w,XCB_ATOM_WM_TRANSIENT_FOR));}
Status NativeOps::modal(Platform& p,std::uintptr_t w,bool b) noexcept {auto& d=x(p);auto prop=atom(d,"_NET_WM_STATE"),mode=atom(d,"_NET_WM_STATE_MODAL");if(!prop||!mode)return {Error::native_failure};xcb_client_message_event_t m{};m.response_type=XCB_CLIENT_MESSAGE;m.format=32;m.window=w;m.type=prop;m.data.data32[0]=b?1:0;m.data.data32[1]=mode;m.data.data32[3]=1;return checked(d,xcb_send_event_checked(d.c,0,d.screen->root,XCB_EVENT_MASK_SUBSTRUCTURE_REDIRECT|XCB_EVENT_MASK_SUBSTRUCTURE_NOTIFY,reinterpret_cast<const char*>(&m)));}
Status NativeOps::grab_keyboard(Platform& p,std::uintptr_t w,bool b) noexcept {auto& d=x(p);if(!b){if(d.keyboard_grab!=w)return {};auto s=checked(d,xcb_ungrab_keyboard_checked(d.c,XCB_CURRENT_TIME));if(s)d.keyboard_grab=0;return s;}auto* r=xcb_grab_keyboard_reply(d.c,xcb_grab_keyboard(d.c,0,w,XCB_CURRENT_TIME,XCB_GRAB_MODE_ASYNC,XCB_GRAB_MODE_ASYNC),nullptr);if(!r)return {Error::native_failure};auto code=r->status;std::free(r);if(code!=XCB_GRAB_STATUS_SUCCESS)return {Error::native_failure,code};d.keyboard_grab=w;return {};}
Status NativeOps::screensaver(Platform& p,bool b) noexcept {auto& d=x(p);if(d.screensaver_inhibited==b)return {};static xcb_extension_t extension{"MIT-SCREEN-SAVER",0};auto* ext=xcb_get_extension_data(d.c,&extension);if(!ext||!ext->present)return {Error::unsupported};struct Request{std::uint8_t major{},minor{};std::uint16_t length{};std::uint32_t suspend{};} q{};q.suspend=b; iovec v[4]{};v[2]={&q,sizeof(q)};v[3]={nullptr,0};const xcb_protocol_request_t req{2,&extension,5,1};auto s=checked(d,{xcb_send_request(d.c,XCB_REQUEST_CHECKED,v+2,&req)});if(s)d.screensaver_inhibited=b;return s;}
}

namespace uwf::detail {
Status NativeOps::shape(Platform& p,std::uintptr_t w,std::optional<ImageView> image,std::uint8_t threshold) noexcept {
#if __has_include(<X11/extensions/shapeproto.h>)
    auto& d=x(p);static xcb_extension_t extension{"SHAPE",0};auto* ext=xcb_get_extension_data(d.c,&extension);if(!ext||!ext->present)return {Error::unsupported};
    if(!image){xShapeMaskReq q{};q.op=ShapeSet;q.destKind=ShapeBounding;q.dest=w;q.src=XCB_NONE;iovec v[4]{};v[2]={&q,sizeof(q)};v[3]={nullptr,0};xcb_protocol_request_t req{2,&extension,X_ShapeMask,1};return checked(d,{xcb_send_request(d.c,XCB_REQUEST_CHECKED,v+2,&req)});}
    Buffer<xcb_rectangle_t,64> runs;auto s=alpha_runs(*image,threshold,[&](auto x,auto y,auto len){return runs.push({static_cast<int16_t>(x),static_cast<int16_t>(y),static_cast<uint16_t>(len),1});});if(!s)return s;
    auto bytes=runs.size()*sizeof(xcb_rectangle_t);if(bytes+sizeof(xShapeRectanglesReq)+4>std::uint64_t(xcb_get_maximum_request_length(d.c))*4)return {Error::unsupported};xShapeRectanglesReq q{};q.op=ShapeSet;q.destKind=ShapeBounding;q.ordering=XCB_CLIP_ORDERING_YX_BANDED;q.dest=w;iovec v[6]{};v[2]={&q,sizeof(q)};v[3]={nullptr,0};v[4]={runs.view().data(),bytes};v[5]={nullptr,0};xcb_protocol_request_t req{4,&extension,X_ShapeRectangles,1};return checked(d,{xcb_send_request(d.c,XCB_REQUEST_CHECKED,v+2,&req)});
#else
    (void)p;(void)w;(void)image;(void)threshold;return {Error::unsupported};
#endif
}
}

namespace uwf::detail {
Result<std::size_t> NativeOps::icc_profile(Platform& p,std::uintptr_t,std::span<std::byte> output) noexcept {
    auto& d=x(p);std::size_t count=0;auto s=NativeOps::displays(p,[](void* context,const DisplayInfo&) noexcept {++*static_cast<std::size_t*>(context);return true;},&count);if(!s)return std::unexpected(s);
    // _ICC_PROFILE refers to X screen 0 / first Xinerama monitor; don't guess the
    // association for multi-output setups. Single-output screens are unambiguous.
    if(count!=1)return std::unexpected(Status{Error::unsupported});auto* atom_reply=xcb_intern_atom_reply(d.c,xcb_intern_atom(d.c,1,12,"_ICC_PROFILE"),nullptr);if(!atom_reply)return std::unexpected(Status{Error::native_failure});auto prop=atom_reply->atom;std::free(atom_reply);if(!prop)return std::unexpected(Status{Error::unsupported});
    auto units=static_cast<std::uint32_t>(std::min<std::uint64_t>(UINT32_MAX,(std::uint64_t(output.size())+3)/4));auto* r=xcb_get_property_reply(d.c,xcb_get_property(d.c,0,d.screen->root,prop,XCB_GET_PROPERTY_TYPE_ANY,0,units),nullptr);if(!r)return std::unexpected(Status{Error::native_failure});
    if(r->type==XCB_ATOM_NONE||r->format!=8){std::free(r);return std::unexpected(Status{Error::unsupported});}auto n=static_cast<std::size_t>(xcb_get_property_value_length(r));auto total=std::uint64_t(n)+r->bytes_after;if(total>SIZE_MAX){std::free(r);return std::unexpected(Status{Error::unsupported});}if(!output.empty()){if(output.size()<total||r->bytes_after){std::free(r);return std::unexpected(Status{Error::buffer_too_small,static_cast<std::int64_t>(total)});}if(n)std::memcpy(output.data(),xcb_get_property_value(r),n);}std::free(r);return static_cast<std::size_t>(total);
}
}

namespace uwf::detail {
Status NativeOps::request_formats(Platform& p) noexcept {auto& d=x(p);if(auto s=init_clipboard(d);!s)return s;return request(d,d.clipboard->targets);}
Status NativeOps::formats(Platform& p,ClipboardFormatVisitor visitor,void* context) noexcept {
    auto& d=x(p);if(!d.clipboard)return {Error::not_ready};auto& c=*d.clipboard;
    if(!c.owns){if(!c.result)return c.result;if(c.received_target!=c.targets)return {Error::not_ready};}
    // Unknown protocol targets are not MIME payloads; do not report them as such.
    auto visit=[&](xcb_atom_t target)->bool {
        if(target==d.utf8)return visitor(context,"text/plain;charset=utf-8");
        auto* r=xcb_get_atom_name_reply(d.c,xcb_get_atom_name(d.c,target),nullptr);if(!r)return true;
        std::string_view name{xcb_get_atom_name_name(r),static_cast<std::size_t>(xcb_get_atom_name_name_length(r))};
        const bool keep=name.size()>255||name.find('/')==name.npos||name.find('\0')!=name.npos||visitor(context,name);
        std::free(r);return keep;
    };
    if(c.owns){for(auto o:c.offers.view())if(!visit(o.target))break;}
    else {
        const auto bytes=c.received.view();if(bytes.size()%sizeof(xcb_atom_t))return {Error::native_failure};
        for(std::size_t i=0;i<bytes.size();i+=sizeof(xcb_atom_t)){xcb_atom_t target{};std::memcpy(&target,bytes.data()+i,sizeof target);if(!visit(target))break;}
    }
    return {};
}
}
