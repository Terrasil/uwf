#include <tpl/platform.hpp>
#include <iostream>
#include <cstdlib>
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL "<<__LINE__<<": "<<#x<<'\n';std::abort();}}while(0)
int main(){tpl::Platform p;CHECK(p.init());CHECK(p.backend()!=tpl::Backend::headless);auto w=p.create({.title="TPL smoke test",.width=320,.height=240});CHECK(w);CHECK(p.native_handle(*w)->window);CHECK(p.title(*w,"Updated"));CHECK(p.resize(*w,640,480));for(int i=0;i<30;i++){CHECK(p.poll());if(p.state(*w)->width==640)break;CHECK(p.wait(10));}CHECK(p.state(*w)->width==640);CHECK(p.state(*w)->height==480);CHECK(p.window_action(*w,tpl::WindowAction::move,20,30));CHECK(p.window_action(*w,tpl::WindowAction::raise));CHECK(p.show(*w,false));CHECK(p.show(*w));CHECK(p.destroy(*w));CHECK(p.shutdown());std::cout<<"native smoke passed\n";}
