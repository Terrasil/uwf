#pragma once
#include <tpl/platform.hpp>
namespace tpl::detail {
// Alpha is the high byte of AARRGGBB. Runs ordered by y then x; no temporary pixel buffer.
template<class Visitor> [[nodiscard]] Status alpha_runs(ImageView im,std::uint8_t threshold,Visitor visitor) noexcept {
    for(std::uint32_t y=0;y<im.height;++y){auto row=im.pixels.subspan(std::size_t(y)*im.width,im.width);std::uint32_t x=0;
        while(x<im.width){while(x<im.width&&(row[x]>>24)<threshold)++x;auto start=x;while(x<im.width&&(row[x]>>24)>=threshold)++x;if(start!=x&&!visitor(start,y,x-start))return {Error::out_of_memory};}}
    return {};
}
}
