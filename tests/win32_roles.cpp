#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <uwf/uwf.hpp>
#include <cstdio>
#include <cstdlib>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);std::abort();}}while(false)
int main(){
    using namespace uwf;
    Platform p;CHECK(p.init());
    auto owner=p.create({.title="UWF Owner"}),dialog=p.create({.title="Dialog",.width=320,.height=240});CHECK(owner&&dialog);
    auto h=reinterpret_cast<HWND>(p.native_handle(*owner)->native_window);CHECK(IsWindowEnabled(h));
    CHECK(p.set_transient_parent(*dialog,*owner));CHECK(p.set_modal(*dialog,true));CHECK(!IsWindowEnabled(h));
    CHECK(p.show(*dialog,false));CHECK(IsWindowEnabled(h));CHECK(p.show(*dialog,true));CHECK(p.set_modal(*dialog,true));CHECK(p.destroy(*dialog));CHECK(IsWindowEnabled(h));
    auto tip=p.create({.title="Tooltip",.width=100,.height=50,.role=WindowRole::tooltip,.parent=*owner,.offset_x=20,.offset_y=30});CHECK(tip);
    auto th=reinterpret_cast<HWND>(p.native_handle(*tip)->native_window);
    CHECK((GetWindowLongPtrW(th,GWL_STYLE)&WS_POPUP)!=0);
    CHECK((GetWindowLongPtrW(th,GWL_EXSTYLE)&WS_EX_NOACTIVATE)!=0);
    CHECK(GetWindow(th,GW_OWNER)==h);
    CHECK(p.destroy(*owner));CHECK(!IsWindow(th));CHECK(!p.state(*tip));CHECK(p.shutdown());
}
