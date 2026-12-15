#include <tpl/platform.hpp>
#include <tpl/input_mapping.hpp>
#include <tpl/cursor_animation.hpp>
#include <cstdlib>
#include <iostream>
#include <vector>
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL "<<__LINE__<<": "<<#x<<'\n';std::abort();}}while(0)
int main(){using namespace tpl;
static constexpr CursorFrame frames[]={{10,0,0,0},{20,1,1,0},{30,2,2,0}};
constexpr auto anim=CursorAnimation::create(frames);static_assert(anim.has_value());static_assert(anim->frame_at(10)==1&&anim->frame_at(60)==0&&anim->frame_at(60,false)==2);
using Map=ActionMap<Binding{1,20},Binding{2,22,10}>;Input input{};input.keys[0]=(1ull<<20)|(1ull<<22);CHECK(Map::active<1>(input));CHECK(!Map::active<2>(input));input.keys[0]|=1ull<<10;CHECK(Map::active<2>(input));
for(auto mode:{EventMode::state,EventMode::events,EventMode::hybrid}){
Platform p; CHECK(!p.poll());CHECK(p.init({.backend=Backend::headless,.event_mode=mode,.event_reserve=1,.window_reserve=1,.command_reserve=1}));CHECK(!p.init());CHECK(!p.create({.width=0}));auto a=p.create();CHECK(a);auto w=*a;CHECK(p.begin_frame());
for(unsigned i=0;i<Input::key_capacity;i++){CHECK(p.inject({EventType::key_down,w,1,0,0,i}));CHECK(p.state(w)->input.key(i)==(i!=0));}
for(unsigned i=0;i<Input::key_capacity;i++){CHECK(p.inject({EventType::key_up,w,1,0,0,i}));CHECK(!p.state(w)->input.key(i));}
for(int i=0;i<10000;i++){CHECK(p.inject({EventType::raw_mouse,w,1,2,-3}));}
CHECK(p.state(w)->input.dx==20000);CHECK(p.state(w)->input.dy==-30000);CHECK(p.events().size()==(mode==EventMode::events?10000+2*Input::key_capacity:mode==EventMode::hybrid?2*Input::key_capacity:0));CHECK(p.poll());CHECK(p.snapshot(w)->input.dx==20000);CHECK(p.begin_frame());CHECK(p.state(w)->input.dx==0);CHECK(p.events().empty());
std::vector<std::thread> threads;for(int t=0;t<8;t++)threads.emplace_back([&]{CHECK(p.resize(w,2,2).code==Error::wrong_thread);for(int i=0;i<1000;i++)CHECK(p.post({CommandType::resize,w,static_cast<unsigned>(i+1),720}));});for(auto& t:threads)t.join();CHECK(p.poll());CHECK(p.snapshot(w)->width==1000);CHECK(p.events().size()==8000);
CHECK(p.begin_frame());CHECK(p.window_action(w,WindowAction::move,-15,31));CHECK(p.state(w)->x==-15);CHECK(p.state(w)->y==31);CHECK(p.window_action(w,WindowAction::maximize));CHECK(p.state(w)->maximized);CHECK(p.window_action(w,WindowAction::minimize));CHECK(p.state(w)->minimized&&!p.state(w)->maximized);CHECK(p.window_action(w,WindowAction::restore));CHECK(!p.state(w)->minimized);CHECK(p.window_action(w,WindowAction::fullscreen,1));CHECK(p.state(w)->fullscreen);CHECK(!p.window_action(w,WindowAction::opacity,1001));CHECK(!p.attach_surface(w,{}));CHECK(!p.feed_mobile_event({EventType::key_down,w}));CHECK(p.post({.type=CommandType::window_action,.window=w,.action=WindowAction::move,.a=7,.b=9}));CHECK(p.poll());CHECK(p.snapshot(w)->x==7);CHECK(p.begin_frame());CHECK(p.post({CommandType::destroy,w}));CHECK(p.post({CommandType::resize,w,1,1}));CHECK(p.poll().code==Error::invalid_window);CHECK(!p.snapshot(w));CHECK(p.events().empty());CHECK(p.poll());CHECK(!p.destroy(w));
for(int i=0;i<1024;i++)CHECK(p.create());CHECK(p.shutdown());CHECK(!p.post({}));CHECK(p.init({.backend=Backend::headless}));CHECK(p.shutdown());}
std::cout<<"core tests passed (3 modes, > 60k checks)\n";}
