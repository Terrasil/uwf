#include <uwf/platform.hpp>
#include <iostream>
#include <cstdlib>
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL "<<__LINE__<<": "<<#x<<'\n';std::abort();}}while(0)
int main(){uwf::Platform p;CHECK(p.init());CHECK(p.backend()!=uwf::Backend::headless);auto w=p.create({.title="UWF smoke test",.width=320,.height=240});CHECK(w);CHECK(p.native_handle(*w)->window);CHECK(p.title(*w,"Updated"));CHECK(p.resize(*w,640,480));for(int i=0;i<30;i++){CHECK(p.poll());if(p.state(*w)->width==640)break;CHECK(p.wait(10));}CHECK(p.state(*w)->width==640);CHECK(p.state(*w)->height==480);CHECK(p.window_action(*w,uwf::WindowAction::move,20,30));CHECK(p.window_action(*w,uwf::WindowAction::raise));if(p.backend()==uwf::Backend::xcb||p.backend()==uwf::Backend::win32){
 std::array<uint32_t,16> pixels{};pixels.fill(0xffffffff);pixels[0]=0xff000000;
 CHECK(p.set_icon(*w,{pixels,4,4}));CHECK(p.set_cursor(*w,uwf::SystemCursor::hand));CHECK(p.set_cursor(*w,{pixels,4,4},0,0));CHECK(p.set_cursor(*w,uwf::SystemCursor::hidden));CHECK(p.set_cursor(*w,uwf::SystemCursor::arrow));CHECK(p.flash(*w,uwf::Attention::brief));CHECK(p.flash(*w,uwf::Attention::cancel));CHECK(p.size_limits(*w,{100,100,1000,1000}));CHECK(p.warp_cursor(*w,10,20));CHECK(p.poll());
 }CHECK(p.show(*w,false));CHECK(p.show(*w));CHECK(p.destroy(*w));CHECK(p.shutdown());std::cout<<"native smoke passed\n";}
