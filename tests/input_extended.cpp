#include <uwf/uwf.hpp>
#include <cstdio>
#include <cstdlib>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"FAIL %d %s\n",__LINE__,#x);std::abort();}}while(false)
int main(){
    using namespace uwf;
    Platform p;CHECK(p.init({.backend=Backend::headless,.text_input=false}));
    auto a=p.create(),b=p.create();CHECK(a&&b);CHECK(p.text_input_enabled(*a)==false);
    CHECK(p.set_text_input_enabled(*a,true));CHECK(p.inject({EventType::text,*a,1,0,0,65}));CHECK(p.inject({EventType::text,*b,1,0,0,66}));CHECK(p.events().size()==1);
    CHECK(p.set_transient_parent(*b,*a));CHECK(p.transient_parent(*b)==*a);CHECK(!p.set_transient_parent(*a,*b));CHECK(p.window_role(*a)==WindowRole::normal);
    CHECK(p.create({.role=WindowRole::tooltip,.parent=*a}).error().code==Error::unsupported);
    CHECK(p.destroy(*a));CHECK(p.transient_parent(*b)==0);CHECK(p.request_clipboard_formats().code==Error::unsupported);CHECK(p.clipboard_formats(nullptr).code==Error::invalid_argument);CHECK(p.shutdown());
}
