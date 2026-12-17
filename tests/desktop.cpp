#include <uwf/platform.hpp>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>
#include <atomic>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);std::abort();}}while(false)
int main(){using namespace uwf;
 Platform p;CHECK(p.init());auto w=p.create({.width=320,.height=240});CHECK(w);
 unsigned count=0;CHECK(p.displays([](void* c,const DisplayInfo& d) noexcept{CHECK(d.id&&d.pixel_width&&d.pixel_height);++*static_cast<unsigned*>(c);return true;},&count));CHECK(count>0);
 auto m=p.metrics(*w);CHECK(m&&m->client.width==320&&m->client.height==240);
 const char text[]="uwf clipboard UTF-8 \xc4\x85\xf0\x9f\x8c\x8d";
 CHECK(p.set_clipboard(text));CHECK(p.request_clipboard());auto size=p.clipboard();CHECK(size&&*size==sizeof(text)-1);char buf[128]{};CHECK(p.clipboard(buf));CHECK(std::strcmp(buf,text)==0);char small[1];CHECK(p.clipboard(small).error().code==Error::buffer_too_small);
 if(p.backend()==Backend::xcb){
  std::uintptr_t display=0;bool named=false;struct Data{std::uintptr_t* id;bool* named;};Data data{&display,&named};CHECK(p.displays([](void* c,const DisplayInfo& d)noexcept{auto& x=*static_cast<Data*>(c);*x.id=d.id;*x.named=!d.name.empty();return false;},&data));if(named){unsigned modes=0;CHECK(p.display_modes(display,[](void* c,const DisplayMode& m)noexcept{CHECK(m.width&&m.height);++*static_cast<unsigned*>(c);return true;},&modes));CHECK(modes>0);std::printf("RandR output and %u modes verified\n",modes);}
  auto pass=p.window_action(*w,WindowAction::mouse_passthrough,1);if(pass){CHECK(p.window_action(*w,WindowAction::mouse_passthrough,0));std::puts("X11 input-shape passthrough toggled");}else CHECK(pass.code==Error::unsupported);
  CHECK(p.set_resizable(*w,false));CHECK(p.resize(*w,360,260));CHECK(p.set_resizable(*w,true));CHECK(p.window_action(*w,WindowAction::bordered,0));CHECK(p.window_action(*w,WindowAction::bordered,1));
  Platform other;CHECK(other.init());CHECK(other.request_clipboard());CHECK(other.clipboard().error().code==Error::not_ready);
  bool received=false;for(int i=0;i<100;++i){CHECK(p.poll());CHECK(other.poll());auto r=other.clipboard(buf);if(r){CHECK(*r==sizeof(text)-1);CHECK(std::strcmp(buf,text)==0);received=true;break;}CHECK(r.error().code==Error::not_ready);CHECK(other.wait(1));}CHECK(received);CHECK(other.shutdown());
 }
 if constexpr(threading_enabled){
  std::atomic<bool> sent{};std::thread producer([&]{std::this_thread::sleep_for(std::chrono::milliseconds(30));CHECK(p.post({CommandType::request_close,*w}));sent.store(true,std::memory_order_release);});
  while(!p.state(*w)->close_requested){CHECK(p.wait());CHECK(p.update());}
  producer.join();CHECK(sent.load(std::memory_order_acquire));
 }
 CHECK(p.shutdown());std::puts("desktop tests passed");
}
