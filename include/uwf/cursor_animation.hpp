#pragma once
#include <cstdint>
#include <span>
#include <expected>
#include <limits>
namespace uwf {
// Pure timeline; does not allocate or call OS. Frame data and native cursors are caller-owned.
struct CursorFrame {std::uint64_t duration_ns;std::int32_t hotspot_x{},hotspot_y{};std::uintptr_t native_cursor{};};
struct CursorAnimation {
    std::span<const CursorFrame> frames;std::uint64_t period_ns{};
    static constexpr std::expected<CursorAnimation,bool> create(std::span<const CursorFrame> f) noexcept {
        std::uint64_t sum=0;for(auto& x:f){if(!x.duration_ns||x.duration_ns>UINT64_MAX-sum)return std::unexpected(false);sum+=x.duration_ns;}if(!sum)return std::unexpected(false);return CursorAnimation{f,sum};
    }
    [[nodiscard]] constexpr std::size_t frame_at(std::uint64_t elapsed,bool loop=true) const noexcept {
        if(frames.empty()||!period_ns)return 0;if(!loop&&elapsed>=period_ns)return frames.size()-1;auto t=elapsed%period_ns;for(std::size_t i=0;i<frames.size();++i){if(t<frames[i].duration_ns)return i;t-=frames[i].duration_ns;}return frames.size()-1;
    }
};
}
