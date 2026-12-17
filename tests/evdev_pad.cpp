#include "../src/evdev_pad.hpp"
#include <cstdlib>
#include <cstdio>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);std::abort();}}while(false)
int main(){
    using namespace uwf;using namespace uwf::detail;
    EvdevPadState p;CHECK(p.recovery_needed());
    std::array<EvdevAxis,8> axes{};
    for(unsigned i=0;i<4;i++)axes[i]={-32768,32767,0,true};
    axes[4]={0,255,90,true};axes[5]={0,255,200,true};
    axes[6]={-1,1,0,true};axes[7]={-1,1,0,true};
    p.snapshot(axes,0);CHECK(p.state().connected&&p.state().lt==90&&p.state().rt==200&&p.state().packet==1);
    p.event(EV_KEY,BTN_SOUTH,1);p.event(EV_ABS,ABS_X,32767);
    CHECK(!p.state().down(PadButton::south)&&p.state().lx==0);
    p.event(EV_SYN,SYN_REPORT,0);CHECK(p.state().down(PadButton::south)&&p.state().lx==32767&&p.state().packet==2);
    p.event(EV_KEY,BTN_TL2,1);p.event(EV_ABS,ABS_Z,12);p.event(EV_SYN,SYN_REPORT,0);CHECK(p.state().lt==255);
    p.event(EV_KEY,BTN_TL2,0);p.event(EV_SYN,SYN_REPORT,0);CHECK(p.state().lt==12);
    p.event(EV_KEY,BTN_DPAD_UP,1);p.event(EV_ABS,ABS_HAT0Y,-1);p.event(EV_SYN,SYN_REPORT,0);CHECK(p.state().down(PadButton::up));
    p.event(EV_KEY,BTN_DPAD_UP,0);p.event(EV_SYN,SYN_REPORT,0);CHECK(p.state().down(PadButton::up));
    p.event(EV_ABS,ABS_HAT0Y,0);p.event(EV_SYN,SYN_REPORT,0);CHECK(!p.state().down(PadButton::up));
    auto previous=p.state();p.event(EV_ABS,ABS_X,-32768);p.event(EV_SYN,SYN_DROPPED,0);p.event(EV_SYN,SYN_REPORT,0);
    CHECK(p.recovery_needed()&&p.state().packet==previous.packet&&p.state().lx==previous.lx);
    axes[0].value=-32768;p.snapshot(axes,0);CHECK(!p.recovery_needed()&&p.state().lx==-32768&&!p.state().down(PadButton::south));
    auto packet=p.state().packet;p.event(EV_KEY,BTN_SOUTH,2);p.event(EV_SYN,SYN_REPORT,0);CHECK(p.state().packet==packet);
}
