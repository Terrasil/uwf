#include <tpl/platform.hpp>
#include <chrono>
#include <algorithm>
#include <array>
#include <iostream>
#include <atomic>
using namespace tpl;
int main(){
 Platform p; if(!p.init({.backend=Backend::headless,.event_mode=EventMode::state}))return 1;
 auto w=p.create(); if(!w)return 1;
 constexpr int n=1000000; std::array<double,9> times{};
 for(auto& t:times){auto start=std::chrono::steady_clock::now();for(int i=0;i<n;++i){auto s=p.update(*w);if(!s||!*s)return 1;std::atomic_signal_fence(std::memory_order_seq_cst);} auto end=std::chrono::steady_clock::now();t=std::chrono::duration<double,std::nano>(end-start).count()/n;}
 std::ranges::sort(times);std::cout<<"empty headless update median "<<times[4]<<" ns; min "<<times[0]<<"; max "<<times[8]<<'\n';
 return p.shutdown()?0:1;
}
