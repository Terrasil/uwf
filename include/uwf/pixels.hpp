#pragma once
#include <uwf/platform.hpp>

namespace uwf {
// Numeric AARRGGBB, straight alpha -> premultiplied with exact floor(c*a/255).
// Input and output may be identical; partial overlap is not supported.
[[nodiscard]] constexpr std::uint32_t premultiply_argb(std::uint32_t c) noexcept {
    const std::uint32_t a=c>>24;
    // Two independent 16-bit lanes. Products <= 65025, corrected values < 65536.
    auto rb=(c&0x00ff00ffu)*a;
    auto g=((c>>8)&255u)*a;
    rb+=0x00010001u+((rb>>8)&0x00ff00ffu);
    g+=1u+(g>>8);
    return (c&0xff000000u)|((rb>>8)&0x00ff00ffu)|(g&0xff00u);
}
[[nodiscard]] Status premultiply_argb(std::span<const std::uint32_t> input,
                                     std::span<std::uint32_t> output) noexcept;
}
