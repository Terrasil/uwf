// Native regression test. The public example remains OS independent.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <uwf/platform.hpp>
#include <cstdio>
#include <cstdlib>

#define CHECK(x) do { if(!(x)) { std::fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x); std::abort(); } } while(false)

static bool equal(uwf::Rect a,uwf::Rect b) noexcept {
    return a.x==b.x&&a.y==b.y&&a.width==b.width&&a.height==b.height;
}
static void check_style(HWND h,bool bordered,bool resizable) {
    constexpr DWORD mask=WS_OVERLAPPEDWINDOW|WS_POPUP;
    DWORD expected=bordered?WS_OVERLAPPEDWINDOW:WS_POPUP;
    if(bordered&&!resizable)expected&=~WS_MAXIMIZEBOX;
    CHECK((static_cast<DWORD>(GetWindowLongPtrW(h,GWL_STYLE))&mask)==expected);
}
int main() {
    using namespace uwf;
    Platform p;CHECK(p.init());
    auto w=p.create({.title="uwf native style regression",.width=640,.height=480});CHECK(w);
    CHECK(p.window_action(*w,WindowAction::move,100,100));CHECK(p.update());
    auto n=p.native_handle(*w);CHECK(n);auto h=reinterpret_cast<HWND>(n->window);
    auto original=p.metrics(*w);CHECK(original);check_style(h,true,true);
    for(int i=0;i<32;++i) {
        CHECK(p.begin_frame());CHECK(p.window_action(*w,WindowAction::resizable,0));
        CHECK(p.poll());check_style(h,true,false);
        auto m=p.metrics(*w);CHECK(m);CHECK(equal(m->client,original->client));
        CHECK(equal(m->frame,original->frame));
        SendMessageW(h,WM_SYSCOMMAND,SC_MAXIMIZE,0);CHECK(!IsZoomed(h));
        // Sample actual frame-edge hit codes; the normal sizing codes must be suppressed.
        RECT frame{};CHECK(GetWindowRect(h,&frame));
        auto hit=SendMessageW(h,WM_NCHITTEST,0,MAKELPARAM(frame.left+1,(frame.top+frame.bottom)/2));
        CHECK(hit<HTLEFT||hit>HTBOTTOMRIGHT);
        for(const auto& event:p.events())CHECK(event.type!=EventType::resized&&event.type!=EventType::pixel_resized&&event.type!=EventType::restored);
        CHECK(p.window_action(*w,WindowAction::resizable,1));check_style(h,true,true);
        m=p.metrics(*w);CHECK(m);CHECK(equal(m->client,original->client));CHECK(equal(m->frame,original->frame));
    }
    CHECK(p.window_action(*w,WindowAction::resizable,0));
    CHECK(p.resize(*w,700,500));auto m=p.metrics(*w);CHECK(m&&m->client.width==700&&m->client.height==500);
    CHECK(p.window_action(*w,WindowAction::minimize));CHECK(IsIconic(h));
    CHECK(p.window_action(*w,WindowAction::restore));CHECK(!IsIconic(h));
    m=p.metrics(*w);CHECK(m);
    CHECK(p.window_action(*w,WindowAction::bordered,0));check_style(h,false,false);
    auto b=p.metrics(*w);CHECK(b&&equal(b->client,m->client));
    CHECK(p.window_action(*w,WindowAction::bordered,1));check_style(h,true,false);
    b=p.metrics(*w);CHECK(b&&equal(b->client,m->client));
    CHECK(p.window_action(*w,WindowAction::resizable,1));check_style(h,true,true);
    CHECK(p.set_maximizable(*w,false));
    CHECK(!(GetWindowLongPtrW(h,GWL_STYLE)&WS_MAXIMIZEBOX));
    CHECK(GetWindowLongPtrW(h,GWL_STYLE)&WS_THICKFRAME);
    SendMessageW(h,WM_SYSCOMMAND,SC_MAXIMIZE,0);CHECK(!IsZoomed(h));
    CHECK(p.set_maximizable(*w,true));
    CHECK(p.set_minimizable(*w,false));CHECK(!(GetWindowLongPtrW(h,GWL_STYLE)&WS_MINIMIZEBOX));
    SendMessageW(h,WM_SYSCOMMAND,SC_MINIMIZE,0);CHECK(!IsIconic(h));
    CHECK(p.set_minimizable(*w,true));check_style(h,true,true);
    for(auto theme:{Theme::dark,Theme::light,Theme::system}) {
        auto s=p.set_theme(*w,theme);CHECK(s||s.code==Error::unsupported);
        auto current=p.metrics(*w);CHECK(current);
    }
    CHECK(p.destroy(*w));
    auto fixed=p.create({.title="uwf native fixed window",.width=640,.height=480,.resizable=false});CHECK(fixed);
    n=p.native_handle(*fixed);CHECK(n);h=reinterpret_cast<HWND>(n->window);check_style(h,true,false);
    CHECK(p.window_action(*fixed,WindowAction::resizable,1));check_style(h,true,true);
    CHECK(p.shutdown());std::puts("Win32 native style regression passed");
}
