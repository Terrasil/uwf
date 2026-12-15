#include <tpl/tpl.hpp>
#include <cstdio>
#include <cstdlib>
#define CHECK(x) do { if(!(x)) { std::fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x); std::abort(); } } while(false)
int main() {
    using namespace tpl;
    Platform p;
    CHECK(p.set_theme(1,Theme::dark).code==Error::not_initialized);
    CHECK(p.init({.backend=Backend::headless}));
    auto w=p.create();CHECK(w);
    CHECK(p.set_theme(0,Theme::dark).code==Error::invalid_window);
    CHECK(p.set_theme(*w,static_cast<Theme>(255)).code==Error::invalid_argument);
    CHECK(p.set_corner_style(*w,static_cast<CornerStyle>(255)).code==Error::invalid_argument);
    CHECK(p.set_backdrop(*w,static_cast<Backdrop>(255)).code==Error::invalid_argument);
    CHECK(p.set_theme(*w,Theme::dark).code==Error::unsupported);
    CHECK(p.set_caption_color(*w,Rgb{1,2,3}).code==Error::unsupported);
    CHECK(p.set_caption_color(*w).code==Error::unsupported);
    CHECK(p.set_caption_text_color(*w,Rgb{4,5,6}).code==Error::unsupported);
    CHECK(p.set_border_color(*w,Rgb{7,8,9}).code==Error::unsupported);
    CHECK(p.set_corner_style(*w,CornerStyle::rounded).code==Error::unsupported);
    CHECK(p.set_backdrop(*w,Backdrop::mica).code==Error::unsupported);
    CHECK(p.set_maximizable(*w,false).code==Error::unsupported);
    CHECK(p.set_minimizable(*w,false).code==Error::unsupported);
    auto invalid=p.create({.theme=static_cast<Theme>(255)});CHECK(!invalid&&invalid.error().code==Error::invalid_argument);
    auto unsupported=p.create({.theme=Theme::dark});CHECK(!unsupported&&unsupported.error().code==Error::unsupported);
    CHECK(p.state(*w)->width==1280);CHECK(p.shutdown());
    std::puts("appearance API validation passed");
}
