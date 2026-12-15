#include "native.hpp"
namespace tpl::detail {
#if !defined(TPL_NATIVE_WIN32)
Status NativeOps::change_hdr(Platform&,std::uintptr_t,bool) noexcept {return {Error::unsupported};}
#endif
#if !defined(TPL_NATIVE_WIN32) && !defined(TPL_NATIVE_XCB) && !defined(TPL_NATIVE_COCOA) && !defined(TPL_NATIVE_WAYLAND)
Result<DisplayCapabilities> NativeOps::display_caps(Platform&,std::uintptr_t) noexcept {return std::unexpected(Status{Error::unsupported});}
#endif
#if !defined(TPL_NATIVE_WIN32) && !defined(TPL_NATIVE_XCB) && !defined(TPL_NATIVE_COCOA)
Status NativeOps::change_mode(Platform&,std::uintptr_t,const DisplayMode&) noexcept {return {Error::unsupported};}
#endif
}
