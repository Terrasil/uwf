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
#if TPL_HAPTICS
    Haptics h;CHECK(!h.is_open());CHECK(h.open("").code==Error::invalid_argument);CHECK(!h.open("/tpl_nonexistent_input_device"));CHECK(!h.capabilities());CHECK(!h.upload({}));CHECK(!h.play(0));CHECK(!h.close());
#endif
#if TPL_MONITOR_CONTROL
    CHECK(!physical_monitor_count(0));CHECK(!monitor_control(0,0,MonitorControl::brightness));CHECK(!set_monitor_control(0,0,MonitorControl::contrast,50));
#if !defined(_WIN32)
    CHECK(physical_monitor_count(1).error().code==Error::unsupported);CHECK(monitor_control(1,0,MonitorControl::contrast).error().code==Error::unsupported);
#endif
#endif
    CHECK(enumerate_android_devices(nullptr,nullptr).code==Error::invalid_argument);
    return 0;
}
