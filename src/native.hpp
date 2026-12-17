#pragma once
#include <uwf/platform.hpp>
namespace uwf::detail {
struct NativeOps {
    static void*& data(Platform& p) noexcept{return p.native_;}
    static const Config& config(Platform& p) noexcept{return p.config_;}
    static void bind(Platform& p,Window id,std::uintptr_t n) noexcept {if(auto* r=p.find(id))r->native=n;}
    static Window lookup(Platform& p,std::uintptr_t n) noexcept {for(auto& r:p.windows_.view())if(r.native==n)return r.state.id;return 0;}
    static void event(Platform& p,Event e) noexcept {auto s=p.emit(e);if(!s)p.report_async({s,e.window,AsyncSource::native_event,{},e.type});}
    static Status init(Platform&) noexcept;
    static void shutdown(Platform&) noexcept;
    static Result<std::uintptr_t> create(Platform&,Window,const WindowDesc&) noexcept;
    static Status destroy(Platform&,std::uintptr_t) noexcept;
    static Status resize(Platform&,std::uintptr_t,std::uint32_t,std::uint32_t) noexcept;
    static Status show(Platform&,std::uintptr_t,bool) noexcept;
    static Status title(Platform&,std::uintptr_t,std::string_view) noexcept;
    static Status poll(Platform&) noexcept;
    static void* connection(Platform&) noexcept;
    static std::uintptr_t surface_handle(Platform&,std::uintptr_t) noexcept;
    static Status action(Platform&,std::uintptr_t,WindowAction,std::int32_t,std::int32_t) noexcept;
    static Status appearance(Platform&,std::uintptr_t,AppearanceAttribute,std::uint32_t) noexcept;
    static Status icon(Platform&,std::uintptr_t,ImageView) noexcept;
    static Status cursor(Platform&,std::uintptr_t,SystemCursor) noexcept;
    static Status cursor(Platform&,std::uintptr_t,ImageView,std::uint32_t,std::uint32_t) noexcept;
    static Status flash(Platform&,std::uintptr_t,Attention) noexcept;
    static Status progress(Platform&,std::uintptr_t,ProgressState,std::uint32_t) noexcept;
    static Status limits(Platform&,std::uintptr_t,SizeLimits) noexcept;
    static Result<Rect> safe_area(Platform&,std::uintptr_t) noexcept;
    static Result<std::size_t> icc_profile(Platform&,std::uintptr_t,std::span<std::byte>) noexcept;
    static Status shape(Platform&,std::uintptr_t,std::optional<ImageView>,std::uint8_t) noexcept;
    static Status aspect(Platform&,std::uintptr_t,AspectLimits) noexcept;
    static Status transient(Platform&,std::uintptr_t,std::uintptr_t) noexcept;
    static Status modal(Platform&,std::uintptr_t,bool) noexcept;
    static Status grab_keyboard(Platform&,std::uintptr_t,bool) noexcept;
    static Status screensaver(Platform&,bool) noexcept;
    static Status set_formats(Platform&,std::span<const ClipboardFormat>) noexcept;
    static Status request_formats(Platform&) noexcept;
    static Status formats(Platform&,ClipboardFormatVisitor,void*) noexcept;
    static Status set_data(Platform&,std::string_view,std::span<const std::byte>) noexcept;
    static Status request_data(Platform&,std::string_view) noexcept;
    static Result<std::size_t> get_data(Platform&,std::string_view,std::span<std::byte>) noexcept;
    static Status relative(Platform&,std::uintptr_t,bool) noexcept;
    static Result<GlobalPointer> global_pointer(Platform&) noexcept;
    static Status warp_global(Platform&,std::int32_t,std::int32_t) noexcept;
    static Status warp(Platform&,std::uintptr_t,std::int32_t,std::int32_t) noexcept;
    static Status attach(Platform&,Window,MobileSurface) noexcept;
    static Status detach(Platform&,Window) noexcept;
    static Status wait(Platform&,std::uint32_t) noexcept;
    static Status displays(Platform&,DisplayVisitor,void*) noexcept;
    static Status modes(Platform&,std::uintptr_t,ModeVisitor,void*) noexcept;
    static Result<DisplayCapabilities> display_caps(Platform&,std::uintptr_t) noexcept;
    static Status change_mode(Platform&,std::uintptr_t,const DisplayMode&) noexcept;
    static Status change_hdr(Platform&,std::uintptr_t,bool) noexcept;
    static Result<WindowMetrics> metrics(Platform&,std::uintptr_t) noexcept;
    static Status set_clipboard(Platform&,std::string_view) noexcept;
    static Status request_clipboard(Platform&) noexcept;
    static Status text_input_rect(Platform&,std::uintptr_t,Rect) noexcept;
    static Result<std::size_t> clipboard(Platform&,std::span<char>) noexcept;
    static Status wake_init(Platform&) noexcept;
    static void wake_shutdown(Platform&) noexcept;
    static Status wake_signal(Platform&) noexcept;
    static void wake_reset(Platform&) noexcept;
    static std::intptr_t wake_handle(Platform& p) noexcept {return p.wake_read_;}
    static Status wait_fd(Platform&,int fd,short events,std::uint32_t) noexcept;
    static Status wait_headless(Platform&,std::uint32_t) noexcept;
#if defined(UWF_NATIVE_COCOA)
    static void wake_cocoa() noexcept;
#endif
    static std::uintptr_t handle(Platform& p,Window w) noexcept {auto* r=p.find(w);return r?r->native:0;}
    static Record* record(Platform& p,std::uintptr_t n) noexcept {return p.find(lookup(p,n));}
    static std::size_t window_count(Platform& p) noexcept {return p.windows_.size();}
    static bool has_window(Platform& p) noexcept {return p.windows_.size()!=0;}

};
}
