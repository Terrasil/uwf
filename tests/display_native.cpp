#include <uwf/uwf.hpp>
#include <cstdio>
#include <cstdlib>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);std::abort();}}while(false)
using namespace uwf;
int main(){Platform p;CHECK(p.init());auto w=p.create({.width=320,.height=200});CHECK(w);CHECK(p.update());std::uintptr_t id{};CHECK(p.displays([](void* c,const DisplayInfo& d) noexcept{*static_cast<std::uintptr_t*>(c)=d.id;return false;},&id));CHECK(id);auto caps=p.display_capabilities(id);CHECK(caps);std::printf("rotation=%u HDR=%u VRR=%u\n",unsigned(caps->rotation),unsigned(caps->hdr_supported),unsigned(caps->vrr_supported));DisplayMode current{};CHECK(p.display_modes(id,[](void* c,const DisplayMode& m) noexcept{if(m.current)*static_cast<DisplayMode*>(c)=m;return true;},&current));CHECK(current.native_id);CHECK(p.set_display_mode(id,current));CHECK(p.center_window(*w,id));CHECK(p.update());CHECK(p.window_display(*w));CHECK(p.shutdown());}
