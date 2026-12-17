#include <uwf/uwf.hpp>
#include <chrono>
#include <iostream>
#include <vector>
#include <atomic>
#include <algorithm>
#include <array>
#include <cstdlib>
using namespace uwf;
static volatile std::uint64_t benchmark_sink;
#if defined(__GNUC__) || defined(__clang__)
#define NOINLINE __attribute__((noinline))
#else
#define NOINLINE __declspec(noinline)
#endif
NOINLINE void old_pixels(std::span<const std::uint32_t> src,std::span<std::uint32_t> dst){
    for(std::size_t i=0;i<src.size();++i){auto c=src[i],a=c>>24;dst[i]=(a<<24)|((((c>>16)&255)*a/255)<<16)|((((c>>8)&255)*a/255)<<8)|((c&255)*a/255);}
}
NOINLINE void new_pixels(std::span<const std::uint32_t> src,std::span<std::uint32_t> dst){if(!premultiply_argb(src,dst))std::abort();}
NOINLINE unsigned old_checksum(const std::uint8_t* src){unsigned sum=0;for(unsigned i=0;i<128;++i)sum+=src[i];return sum&255;}
NOINLINE unsigned new_checksum(const std::uint8_t* src){std::uint8_t sum=0;for(unsigned i=0;i<128;++i)sum=static_cast<std::uint8_t>(sum+src[i]);return sum;}
#if UWF_HID
NOINLINE void old_hid(std::span<const std::byte> report,const HidField& field,std::span<std::int64_t> out){
    for(std::uint32_t i=0;i<field.count;++i){auto v=hid_read_value(report,field,i);if(!v)std::abort();out[i]=*v;}
}
NOINLINE void new_hid(std::span<const std::byte> report,const HidField& field,std::span<std::int64_t> out){if(!hid_read_values(report,field,out))std::abort();}
#endif
template<class Old,class New>
void measure(const char* label,Old old,New fresh,unsigned rounds,std::size_t units){
    std::array<double,9> a{},b{};
    auto run=[&](auto& fn){auto start=std::chrono::steady_clock::now();std::uint64_t acc=0;
        for(unsigned i=0;i<rounds;++i){acc+=fn(i);std::atomic_signal_fence(std::memory_order_seq_cst);}
        auto end=std::chrono::steady_clock::now();benchmark_sink=acc;
        return std::chrono::duration<double,std::nano>(end-start).count()/(double(rounds)*units);};
    for(unsigned i=0;i<a.size();++i){if(i%2){b[i]=run(fresh);a[i]=run(old);}else{a[i]=run(old);b[i]=run(fresh);}}
    std::sort(a.begin(),a.end());std::sort(b.begin(),b.end());
    std::cout<<label<<" ns/unit old "<<a[4]<<" ["<<a.front()<<","<<a.back()<<"] new "<<b[4]<<" ["<<b.front()<<","<<b.back()<<"] speedup "<<a[4]/b[4]<<"x\n";
}
int main(){
    std::uint32_t rng=123;auto next=[&]{rng=rng*1664525u+1013904223u;return rng;};
    std::vector<std::uint32_t> pixels(65536),out(pixels.size()),ref(out.size());for(auto& p:pixels)p=next();
    old_pixels(pixels,ref);new_pixels(pixels,out);if(out!=ref)return 1;
    measure("ARGB 65536", [&](unsigned i){old_pixels(pixels,out);return out[i%out.size()];},[&](unsigned i){new_pixels(pixels,out);return out[i%out.size()];},1200,pixels.size());
    std::array<std::uint8_t,8192> blocks{};for(auto& b:blocks)b=next()>>24;
    measure("EDID checksum (128B)",[&](unsigned i){return old_checksum(blocks.data()+(i%64)*128);},[&](unsigned i){return new_checksum(blocks.data()+(i%64)*128);},1500000,1);
#if UWF_HID
    std::array<std::byte,4096> report{};for(auto& b:report)b=std::byte(next()>>24);
    std::array<std::int64_t,1024> values{},expected{};
    for(auto width:{8u,16u,32u,12u}){
        HidField f{HidReportKind::input,0,0,width,1024,2,-1,INT64_MAX};
        old_hid(report,f,expected);new_hid(report,f,values);if(values!=expected)return 1;
        auto label="HID "+std::to_string(width)+"bit (1024)";
        measure(label.c_str(),[&](unsigned i){old_hid(report,f,values);return std::uint64_t(values[i%values.size()]);},[&](unsigned i){new_hid(report,f,values);return std::uint64_t(values[i%values.size()]);},15000,values.size());
    }
#endif
}
