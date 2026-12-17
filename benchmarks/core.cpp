#include <uwf/platform.hpp>
#include <chrono>
#include <iostream>
#include <algorithm>
#include <cstdlib>
using namespace uwf;
int main(){constexpr int n=1000000;for(auto mode:{EventMode::state,EventMode::hybrid,EventMode::events}){Platform p;if(!p.init({.backend=Backend::headless,.event_mode=mode,.event_reserve=n}))return 1;auto w=p.create();if(!w)return 1;std::array<double,9> times{};for(auto& t:times){if(!p.begin_frame())return 1;auto start=std::chrono::steady_clock::now();for(int i=0;i<n;++i)if(!p.inject({EventType::raw_mouse,*w,1,1,-1}))return 1;auto end=std::chrono::steady_clock::now();if(p.state(*w)->input.dx!=n)return 1;t=std::chrono::duration<double,std::nano>(end-start).count()/n;}std::ranges::sort(times);std::cout<<static_cast<int>(mode)<<" median "<<times[4]<<" ns/event; min "<<times[0]<<"; max "<<times[8]<<"; retained "<<p.events().size()<<'\n';if(!p.shutdown())return 1;}}
