#include <uwf/platform.hpp>
#include <cstdlib>
#include <array>
#include <thread>
#include <atomic>
#include <iostream>
#define CHECK(x) do { if(!(x)) {std::cerr<<"FAIL "<<__LINE__<<": "<<#x<<'\n';std::abort();} } while(false)
int main(){using namespace uwf;
 for(auto mode:{EventMode::state,EventMode::hybrid,EventMode::events}){
    Platform p; CHECK(p.init({.backend=Backend::headless,.event_mode=mode}));
    auto a=p.create(), b=p.create(); CHECK(a&&b);
    std::array<Event,4> es{{{EventType::raw_mouse,*a,1,1,2},{EventType::raw_mouse,*a,1,3,4},{EventType::key_down,*b,1,0,0,4},{EventType::raw_mouse,*a,1,-1,2}}};
    CHECK(p.inject_batch(es)); CHECK((*p.state_view(*a))->input.dx==3); CHECK((*p.state_view(*a))->input.dy==8); CHECK((*p.state_view(*b))->input.key(4));
    CHECK(p.events().size()==(mode==EventMode::events?4:mode==EventMode::hybrid?1:0));
    es[1].window=0; CHECK(!p.inject_batch(es)); CHECK(p.state(*a)->input.dx==4);
    CHECK(p.update(*a).value()); CHECK((*p.state_view(*a))->input.dx==0);
    if constexpr(threading_enabled){
        std::atomic<bool> done=false;
        std::thread producer([&]{for(unsigned i=1;i<=20000;++i)CHECK(p.post({CommandType::resize,*a,i,100}));done.store(true,std::memory_order_release);});
        while(!done.load(std::memory_order_acquire)) CHECK(p.update());
        producer.join(); CHECK(p.update()); CHECK(p.state(*a)->width==20000);
    }else CHECK(p.post({}).code==Error::unsupported);
    if constexpr(snapshots_enabled)CHECK(p.snapshot(*a)->width==20000);else CHECK(p.snapshot(*a).error().code==Error::unsupported);
    CHECK(p.shutdown());
 }
 std::cout<<"fast path tests passed\n";
}
