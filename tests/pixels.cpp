#include <uwf/pixels.hpp>
#include <cstdlib>
#include <cstdio>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);std::abort();}}while(false)
static constexpr std::uint32_t reference(std::uint32_t c) {
    auto a=c>>24;
    return (a<<24)|((((c>>16)&255)*a/255)<<16)|((((c>>8)&255)*a/255)<<8)|((c&255)*a/255);
}
int main(){
    using namespace uwf;
    for(unsigned a=0;a<256;++a)for(unsigned b=0;b<256;++b){
        auto c=(a<<24)|(b<<16)|((255-b)<<8)|b;CHECK(premultiply_argb(c)==reference(c));
    }
    std::array<std::uint32_t,1027> in{},out{};
    std::uint32_t rng=123;
    for(auto& c:in){rng=rng*1664525u+1013904223u;c=rng;}
    CHECK(premultiply_argb(in,out));
    for(std::size_t i=0;i<in.size();++i)CHECK(out[i]==reference(in[i]));
    CHECK(premultiply_argb(in,in));CHECK(in==out);
    CHECK(!premultiply_argb(in,std::span{out}.first(5)));
    CHECK(!premultiply_argb(std::span{in}.first(100),std::span{in}.subspan(1)));
    CHECK(premultiply_argb({},{}));
}
