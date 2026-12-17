#include "native.hpp"
#include <chrono>
#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif
namespace uwf::detail {
#if !defined(UWF_NATIVE_WIN32) && !defined(UWF_NATIVE_COCOA)
Status NativeOps::appearance(Platform&,std::uintptr_t,AppearanceAttribute,std::uint32_t) noexcept{return {Error::unsupported};}
#endif
#if !defined(UWF_NATIVE_COCOA) && !defined(UWF_NATIVE_WAYLAND)
std::uintptr_t NativeOps::surface_handle(Platform&,std::uintptr_t w) noexcept{return w;}
#endif
#if !defined(UWF_NATIVE_ANDROID) && !defined(UWF_NATIVE_UIKIT)
Status NativeOps::attach(Platform&,Window,MobileSurface) noexcept{return {Error::unsupported};}
Status NativeOps::detach(Platform&,Window) noexcept{return {Error::unsupported};}
#endif
#if !defined(UWF_NATIVE_WIN32) && !defined(UWF_NATIVE_XCB) && !defined(UWF_NATIVE_WAYLAND) && !defined(UWF_NATIVE_COCOA)
Status NativeOps::wait(Platform&,std::uint32_t ms) noexcept{
#if defined(_WIN32)
Sleep(ms==INFINITE?INFINITE-1:ms);
#else
std::this_thread::sleep_for(std::chrono::milliseconds(ms));
#endif
return {};}
Status NativeOps::action(Platform&,std::uintptr_t,WindowAction,std::int32_t,std::int32_t) noexcept{return {Error::unsupported};}
#endif
}

namespace uwf::detail {
#if !defined(UWF_NATIVE_WIN32) && !defined(UWF_NATIVE_XCB) && !defined(UWF_NATIVE_COCOA)
Result<GlobalPointer> NativeOps::global_pointer(Platform&) noexcept{return std::unexpected(Status{Error::unsupported});}
Status NativeOps::warp_global(Platform&,std::int32_t,std::int32_t) noexcept{return {Error::unsupported};}
#endif
#if !defined(UWF_NATIVE_WIN32) && !defined(UWF_NATIVE_XCB)
Status NativeOps::relative(Platform&,std::uintptr_t,bool) noexcept{return {Error::unsupported};}
#endif
#if !defined(UWF_NATIVE_WIN32) && !defined(UWF_NATIVE_XCB) && !defined(UWF_NATIVE_COCOA)
Status NativeOps::icon(Platform&,std::uintptr_t,ImageView) noexcept{return {Error::unsupported};}
Status NativeOps::cursor(Platform&,std::uintptr_t,SystemCursor) noexcept{return {Error::unsupported};}
Status NativeOps::cursor(Platform&,std::uintptr_t,ImageView,std::uint32_t,std::uint32_t) noexcept{return {Error::unsupported};}
Status NativeOps::flash(Platform&,std::uintptr_t,Attention) noexcept{return {Error::unsupported};}
Status NativeOps::warp(Platform&,std::uintptr_t,std::int32_t,std::int32_t) noexcept{return {Error::unsupported};}
#endif
#if !defined(UWF_NATIVE_WIN32) && !defined(UWF_NATIVE_XCB) && !defined(UWF_NATIVE_COCOA) && !defined(UWF_NATIVE_WAYLAND)
Status NativeOps::limits(Platform&,std::uintptr_t,SizeLimits) noexcept{return {Error::unsupported};}
#endif
}

#if !defined(UWF_NATIVE_WIN32)
namespace uwf::detail {Status NativeOps::progress(Platform&,std::uintptr_t,ProgressState,std::uint32_t) noexcept{return {Error::unsupported};}}
#endif

namespace uwf::detail {
#if !defined(UWF_NATIVE_WIN32) && !defined(UWF_NATIVE_XCB) && !defined(UWF_NATIVE_COCOA) && !defined(UWF_NATIVE_WAYLAND)
Status NativeOps::displays(Platform&,DisplayVisitor,void*) noexcept{return {Error::unsupported};}
Status NativeOps::modes(Platform&,std::uintptr_t,ModeVisitor,void*) noexcept{return {Error::unsupported};}
Result<WindowMetrics> NativeOps::metrics(Platform&,std::uintptr_t) noexcept{return std::unexpected(Status{Error::unsupported});}
#endif
#if !defined(UWF_NATIVE_WIN32) && !defined(UWF_NATIVE_COCOA) && !defined(UWF_NATIVE_XCB)
Status NativeOps::set_clipboard(Platform&,std::string_view) noexcept{return {Error::unsupported};}
Result<std::size_t> NativeOps::clipboard(Platform&,std::span<char>) noexcept{return std::unexpected(Status{Error::unsupported});}
#endif
}

#if !defined(UWF_NATIVE_XCB)
namespace uwf::detail {Status NativeOps::request_clipboard(Platform&) noexcept {
#if defined(UWF_NATIVE_WIN32) || defined(UWF_NATIVE_COCOA)
return {};
#else
return {Error::unsupported};
#endif
}}
#endif

#if !defined(UWF_NATIVE_WIN32)
namespace uwf::detail {Status NativeOps::text_input_rect(Platform&,std::uintptr_t,Rect) noexcept{return {Error::unsupported};}}
#endif

namespace uwf::detail {
#if !defined(UWF_NATIVE_XCB) && !defined(UWF_NATIVE_WIN32) && !defined(UWF_NATIVE_COCOA)
Status NativeOps::aspect(Platform&,std::uintptr_t,AspectLimits) noexcept{return {Error::unsupported};}
Status NativeOps::transient(Platform&,std::uintptr_t,std::uintptr_t) noexcept{return {Error::unsupported};}
#endif
#if !defined(UWF_NATIVE_XCB) && !defined(UWF_NATIVE_WIN32)
Status NativeOps::modal(Platform&,std::uintptr_t,bool) noexcept{return {Error::unsupported};}
#endif
#if !defined(UWF_NATIVE_XCB)
Status NativeOps::grab_keyboard(Platform&,std::uintptr_t,bool) noexcept{return {Error::unsupported};}
#endif
#if !defined(UWF_NATIVE_XCB) && !defined(UWF_NATIVE_WIN32)
Status NativeOps::screensaver(Platform&,bool) noexcept{return {Error::unsupported};}
#endif
#if !defined(UWF_NATIVE_XCB) && !defined(UWF_NATIVE_COCOA) && !defined(UWF_NATIVE_WIN32)
Status NativeOps::set_formats(Platform&,std::span<const ClipboardFormat>) noexcept{return {Error::unsupported};}
Status NativeOps::set_data(Platform&,std::string_view,std::span<const std::byte>) noexcept{return {Error::unsupported};}
Status NativeOps::request_data(Platform&,std::string_view) noexcept{return {Error::unsupported};}
Result<std::size_t> NativeOps::get_data(Platform&,std::string_view,std::span<std::byte>) noexcept{return std::unexpected(Status{Error::unsupported});}
#endif
}

#if !defined(UWF_NATIVE_XCB) && !defined(UWF_NATIVE_WIN32)
namespace uwf::detail {Status NativeOps::shape(Platform&,std::uintptr_t,std::optional<ImageView>,std::uint8_t) noexcept{return {Error::unsupported};}}
#endif

namespace uwf::detail {
#if !defined(UWF_NATIVE_COCOA)
Result<Rect> NativeOps::safe_area(Platform&,std::uintptr_t) noexcept{return std::unexpected(Status{Error::unsupported});}
#endif
#if !defined(UWF_NATIVE_XCB) && !defined(UWF_NATIVE_WIN32) && !defined(UWF_NATIVE_COCOA)
Result<std::size_t> NativeOps::icc_profile(Platform&,std::uintptr_t,std::span<std::byte>) noexcept{return std::unexpected(Status{Error::unsupported});}
#endif
}

namespace uwf::detail {
#if !defined(UWF_NATIVE_XCB)
Status NativeOps::request_formats(Platform&) noexcept {
#if defined(UWF_NATIVE_WIN32) || defined(UWF_NATIVE_COCOA)
    return {};
#else
    return {Error::unsupported};
#endif
}
#endif
#if !defined(UWF_NATIVE_XCB) && !defined(UWF_NATIVE_WIN32) && !defined(UWF_NATIVE_COCOA)
Status NativeOps::formats(Platform&,ClipboardFormatVisitor,void*) noexcept{return {Error::unsupported};}
#endif
}
