#pragma once
#include <uwf/platform.hpp>
namespace uwf::gl {
// No rendering, GL loader or platform headers in the public API.
enum class Profile : std::uint8_t { core, compatibility, es };
struct Config {
    unsigned major=3,minor=3;
    Profile profile=Profile::core;
    std::uint8_t red=8,green=8,blue=8,alpha=0,depth=24,stencil=8,samples=0;
    bool debug=false;
};
using Proc=void(*)();
// Explicit lifetime; window and Platform must outlive the context. Create on the
// window owner thread. Context is current on success. Release it before moving
// rendering to another thread. Never use one context simultaneously on two threads.
class Context {
    void* impl_{};
public:
    Context()=default; Context(const Context&)=delete; Context& operator=(const Context&)=delete;
    ~Context()=default;
    [[nodiscard]] bool valid() const noexcept {return impl_!=nullptr;}
    [[nodiscard]] Status create(NativeHandle,Config={}) noexcept;
    [[nodiscard]] Status create(Platform& p,Window w,Config c={}) noexcept {auto h=p.native_handle(w);return h?create(*h,c):h.error();}
    [[nodiscard]] Status destroy() noexcept;
    [[nodiscard]] Status make_current() noexcept;
    [[nodiscard]] Status release_current() noexcept;
    [[nodiscard]] Status swap() noexcept;
    [[nodiscard]] Status swap_interval(int interval) noexcept;
    // Notify when the drawable changes size (Wayland requires explicit size).
    [[nodiscard]] Status resize(std::uint32_t width,std::uint32_t height) noexcept;
    [[nodiscard]] Proc proc(const char* name) const noexcept;
};
namespace detail {
[[nodiscard]] constexpr bool valid(Config c) noexcept {return c.major>0&&c.major<=9&&c.minor<=9&&c.profile<=Profile::es;}
}
}
