#include <uwf/pixels.hpp>
namespace uwf {
namespace {
void convert(const std::uint32_t* __restrict src,std::uint32_t* __restrict dst,std::size_t n) noexcept {
    for(std::size_t i=0;i<n;++i)dst[i]=premultiply_argb(src[i]);
}
}
Status premultiply_argb(std::span<const std::uint32_t> input,std::span<std::uint32_t> output) noexcept {
    if(output.size()<input.size())return {Error::buffer_too_small,static_cast<std::int64_t>(input.size())};
    if(input.empty())return {};
    if(input.data()==output.data()) {
        for(auto& c:output.first(input.size())) c=premultiply_argb(c);
    } else {
        const auto src=reinterpret_cast<std::uintptr_t>(input.data()), dst=reinterpret_cast<std::uintptr_t>(output.data());
        if((src<dst?dst-src:src-dst)<input.size_bytes())return {Error::invalid_argument};
        convert(input.data(),output.data(),input.size());
    }
    return {};
}
}
