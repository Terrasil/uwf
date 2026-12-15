#include <tpl/tpl.hpp>
#include <cstdlib>
#include <cstdio>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);std::abort();}}while(false)
int main(){using namespace tpl;
    Platform p;CHECK(p.init({.backend=Backend::headless}));auto w=p.create();CHECK(w);CHECK(p.set_text_input_rect(*w,{0,0,20,20}).code==Error::unsupported);CHECK(p.set_text_input_rect(0,{}).code==Error::invalid_window);CHECK(!p.create({.graphics=GraphicsApi::opengl}));CHECK(!p.create({.graphics=GraphicsApi::direct3d12}));CHECK(p.shutdown());
#if TPL_JOYSTICK
    Joystick j;CHECK(!j.is_open());CHECK(j.open("").code==Error::invalid_argument);CHECK(j.close().code==Error::not_initialized);CHECK(!j.axes());CHECK(!j.buttons());CHECK(!j.info());CHECK(!j.read({}));CHECK(!j.open("/tpl_nonexistent_input_device"));CHECK(!j.is_open());
#endif
#if TPL_DIALOGS
    auto m=dialog::message({.backend=Backend::headless},{});CHECK(!m&&m.error().code==Error::unsupported);auto f=dialog::file({.backend=Backend::headless},{},nullptr);CHECK(!f&&f.error().code==Error::invalid_argument);
#endif
    CHECK(enumerate_android_devices(nullptr,nullptr).code==Error::invalid_argument);
    return 0;
}
