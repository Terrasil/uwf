#include <uwf/gamepad_mapping.hpp>
namespace lib=uwf;
#include <array>
#include <chrono>
#include <iostream>
#include <atomic>
#include <algorithm>
using namespace lib;
static volatile unsigned sink;
[[gnu::noinline]] GamepadState read_state(const PreparedGamepadMapping& m,std::span<const NativeButton> b,std::span<const JoystickAxis> a,unsigned packet){auto r=m.read(b,a,packet);if(!r)std::abort();return *r;}
int main(){for(unsigned n:{1u,8u,16u,30u}){
    std::array<NativeButton,32> b{};std::array<ButtonBinding<GamepadButton>,32> bindings{};
    for(unsigned i=0;i<32;++i){b[i]={i, bool(i&1)};bindings[i]={static_cast<GamepadButton>(1u<<i),i};}
    auto map=PreparedGamepadMapping::prepare({std::span{bindings}.first(n),{}},b,{});if(!map)return 1;
    std::array<double,9> dur{};for(auto& t:dur){auto start=std::chrono::steady_clock::now();unsigned sum=0;for(unsigned i=0;i<1500000;++i){b[i%32].down=bool(i&2);sum+=read_state(*map,b,{},i).buttons;std::atomic_signal_fence(std::memory_order_seq_cst);}sink=sum;t=std::chrono::duration<double,std::nano>(std::chrono::steady_clock::now()-start).count()/1500000.;}
    std::sort(dur.begin(),dur.end());std::cout<<n<<" bindings "<<dur[4]<<" ["<<dur.front()<<","<<dur.back()<<"] ns\n";
}}
