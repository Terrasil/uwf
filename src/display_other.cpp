#include "native.hpp"
namespace uwf::detail {
#if !defined(UWF_NATIVE_WIN32)
Status NativeOps::change_hdr(Platform&,std::uintptr_t,bool) noexcept {return {Error::unsupported};}
#endif
#if !defined(UWF_NATIVE_WIN32) && !defined(UWF_NATIVE_XCB) && !defined(UWF_NATIVE_COCOA) && !defined(UWF_NATIVE_WAYLAND)
Result<DisplayCapabilities> NativeOps::display_caps(Platform&,std::uintptr_t) noexcept {return std::unexpected(Status{Error::unsupported});}
#endif
#if !defined(UWF_NATIVE_WIN32) && !defined(UWF_NATIVE_XCB) && !defined(UWF_NATIVE_COCOA)
Status NativeOps::change_mode(Platform&,std::uintptr_t,const DisplayMode&) noexcept {return {Error::unsupported};}
#endif
}
