#include <tpl/platform.hpp>
#include <chrono>
#include <thread>
#include <cstdlib>
#include <cstdio>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);std::abort();}}while(false)
int main(){using namespace tpl;using namespace std::chrono;
 Platform p;CHECK(p.init({.backend=Backend::headless}));auto w=p.create();CHECK(w);
 if constexpr(threading_enabled){
   // Pending before wait, and pending while the native wait is armed.
   CHECK(p.post({CommandType::resize,*w,400,300}));CHECK(p.wait());CHECK(p.update());CHECK(p.state(*w)->width==400);
   for(int i=0;i<32;++i){std::thread t([&]{std::this_thread::sleep_for(milliseconds(2));CHECK(p.post({CommandType::resize,*w,static_cast<unsigned>(500+i),400}));});auto before=steady_clock::now();CHECK(p.wait());auto elapsed=steady_clock::now()-before;t.join();CHECK(elapsed<seconds(2));CHECK(p.update());CHECK(p.state(*w)->width==static_cast<unsigned>(500+i));}
   auto before=steady_clock::now();CHECK(p.wait(30));CHECK(steady_clock::now()-before>=milliseconds(20));
 }else {CHECK(p.wait().code==Error::unsupported);CHECK(p.wait(1));}
 CHECK(p.shutdown());
 CHECK(p.init({.backend=Backend::headless}));CHECK(p.shutdown());
 std::puts("wait/wake tests passed");
}
