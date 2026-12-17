#pragma once
#include <uwf/platform.hpp>
namespace uwf {
struct ImageCursorFrame { ImageView image;std::uint64_t duration_ns{};std::uint32_t hot_x{},hot_y{}; };
class ImageCursorAnimation {
 std::span<const ImageCursorFrame> frames_{};std::uint64_t period_{};std::size_t current_=SIZE_MAX;
public:
 [[nodiscard]] Status init(std::span<const ImageCursorFrame> frames) noexcept {
  std::uint64_t p=0;for(const auto& f:frames){if(!f.image.valid()||f.hot_x>=f.image.width||f.hot_y>=f.image.height||!f.duration_ns||f.duration_ns>UINT64_MAX-p)return {Error::invalid_argument};p+=f.duration_ns;}if(!p)return {Error::invalid_argument};frames_=frames;period_=p;current_=SIZE_MAX;return {};
 }
 // Caller owns frame pixels and clock. No work when the frame has not changed.
 [[nodiscard]] Status update(Platform& p,Window w,std::uint64_t elapsed_ns,bool loop=true) noexcept {
  if(!period_)return {Error::not_initialized};std::size_t index=0;
  if(!loop&&elapsed_ns>=period_)index=frames_.size()-1;else{auto t=elapsed_ns%period_;while(t>=frames_[index].duration_ns)t-=frames_[index++].duration_ns;}
  if(index==current_)return {};const auto& f=frames_[index];auto s=p.set_cursor(w,f.image,f.hot_x,f.hot_y);if(s)current_=index;return s;
 }
 // Time until the next boundary, no work in the platform update path.
 [[nodiscard]] constexpr std::uint64_t next_delay_ns(std::uint64_t elapsed_ns,bool loop=true) const noexcept {
  if(!period_||(!loop&&elapsed_ns>=period_))return UINT64_MAX;
  auto t=elapsed_ns%period_;std::size_t index=0;
  while(t>=frames_[index].duration_ns)t-=frames_[index++].duration_ns;
  if(!loop&&index+1==frames_.size())return UINT64_MAX;
  return frames_[index].duration_ns-t;
 }
 void reset() noexcept {current_=SIZE_MAX;}
};
}
