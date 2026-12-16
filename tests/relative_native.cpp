#include <tpl/tpl.hpp>
#include <cstdio>
#include <cstdlib>
#include <xcb/xcb.h>
#include <xcb/xcbext.h>
#include <sys/uio.h>
#if __has_include(<X11/extensions/xtestproto.h>)
#include <X11/Xmd.h>
#include <X11/extensions/xtestproto.h>
#endif
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);std::abort();}}while(false)
int main(){using namespace tpl;
 Platform p;CHECK(p.init({.backend=Backend::xcb,.event_mode=EventMode::events,.raw_mouse=true}));auto a=p.create({.width=100,.height=100}),b=p.create({.width=100,.height=100});CHECK(a&&b);auto h=p.native_handle(*a),h2=p.native_handle(*b);CHECK(h&&h2);auto* c=static_cast<xcb_connection_t*>(h->connection);
 CHECK(p.warp_global_pointer(300,200));auto pos=p.global_pointer();CHECK(pos&&pos->x==300&&pos->y==200&&pos->known_buttons==7);CHECK(!pos->button(MouseButton::x1));CHECK(p.window_action(*a,WindowAction::focus));CHECK(p.poll());CHECK(p.set_cursor(*a,SystemCursor::hand));CHECK(p.set_relative_mouse_mode(*a,true));CHECK(p.relative_mouse_mode(*a)==true);CHECK(!p.window_action(*b,WindowAction::mouse_capture,1));
#if __has_include(<X11/extensions/xtestproto.h>)
 static xcb_extension_t extension{"XTEST",0};auto* ext=xcb_get_extension_data(c,&extension);if(ext&&ext->present){
  xXTestFakeInputReq q{};q.type=XCB_MOTION_NOTIFY;q.detail=1;q.rootX=7;q.rootY=9; // XTEST relative motion
  iovec v[4]{};v[2]={&q,sizeof(q)};v[3]={nullptr,(-sizeof(q))&3u};xcb_protocol_request_t req{2,&extension,X_XTestFakeInput,1};auto seq=xcb_send_request(c,XCB_REQUEST_CHECKED,v+2,&req);auto* error=xcb_request_check(c,{seq});CHECK(!error);CHECK(p.poll());auto state=p.state_view(*a);CHECK(state);CHECK((*state)->input.dx==7&&(*state)->input.dy==9);std::puts("relative motion 7,9 passed");
 }
#endif
 CHECK(p.window_action(*b,WindowAction::focus));CHECK(p.poll());CHECK(p.relative_mouse_mode(*a)==false);CHECK(p.window_action(*a,WindowAction::focus));CHECK(p.poll());CHECK(p.set_relative_mouse_mode(*a,true));CHECK(p.show(*a,false));CHECK(p.relative_mouse_mode(*a)==false);CHECK(p.show(*a,true));CHECK(p.poll());CHECK(p.window_action(*a,WindowAction::focus));CHECK(p.poll());CHECK(p.set_relative_mouse_mode(*a,true));CHECK(p.destroy(*a));CHECK(p.shutdown());std::puts("relative mode focus, hide and destruction passed");}
