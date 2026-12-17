#pragma once
#include <array>
#include <uwf/keys.hpp>
#include <uwf/display.hpp>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <limits>
#include <mutex>
#include <new>
#include <optional>
#include <span>
#include <string_view>
#include <thread>
#include <type_traits>
#include <utility>
#include <algorithm>

#ifndef UWF_THREADING
#define UWF_THREADING 1
#endif
#ifndef UWF_SNAPSHOTS
#define UWF_SNAPSHOTS UWF_THREADING
#endif

namespace uwf {
inline constexpr bool threading_enabled = UWF_THREADING != 0;
inline constexpr bool snapshots_enabled = UWF_SNAPSHOTS != 0;

enum class Backend : std::uint8_t { automatic, headless, win32, xcb, wayland, cocoa, android, uikit };
enum class Error : std::uint8_t { none, not_initialized, already_initialized, unsupported, wrong_thread, invalid_argument, invalid_window, out_of_memory, native_failure, id_exhausted, reentrant_call, buffer_too_small, not_ready };
struct Status { Error code{}; std::int64_t native{}; constexpr explicit operator bool() const noexcept { return code == Error::none; } };
template<class T> using Result = std::expected<T, Status>;
using Window = std::uint64_t;
enum class EventType : std::uint8_t { close_requested, resized, moved, focus_gained, focus_lost, key_down, key_up, mouse_move, mouse_down, mouse_up, scroll, raw_mouse, text, minimized=13, maximized, restored, pixel_resized, surface_lost, surface_available, shown, hidden, fullscreen_changed, exposed, mouse_enter, mouse_leave, dpi_changed, display_changed, touch_down, touch_up, touch_move, pen_down, pen_up, pen_move, device_changed, clipboard_changed, touch_cancel, pen_cancel };
// Mouse button events contain the cursor position at the time of the event (a,b), in window coordinates.
struct Event { EventType type{}; Window window{}; std::uint64_t time_ns{}; std::int32_t a{},b{}; std::uint32_t code{}; std::int64_t native{}; };
static_assert(std::is_trivially_copyable_v<Event>);
// For touch/pen events, code is the contact ID and native stores optional pressure and tilt.
// Pressure is 0..65535; tilt is in hundredths of degrees. Flags distinguish unsupported values.
struct PointerAttributes {std::uint16_t pressure{};std::int16_t tilt_x{},tilt_y{};bool has_pressure{},has_tilt{};};
[[nodiscard]] constexpr std::int64_t pack_pointer(PointerAttributes a) noexcept {
    return static_cast<std::int64_t>(std::uint64_t(a.pressure)|(std::uint64_t(static_cast<std::uint16_t>(a.tilt_x))<<16)|(std::uint64_t(static_cast<std::uint16_t>(a.tilt_y))<<32)|(std::uint64_t(a.has_pressure)<<48)|(std::uint64_t(a.has_tilt)<<49));
}
[[nodiscard]] constexpr PointerAttributes pointer_attributes(const Event& e) noexcept {
    auto v=static_cast<std::uint64_t>(e.native);return {static_cast<std::uint16_t>(v),static_cast<std::int16_t>(v>>16),static_cast<std::int16_t>(v>>32),bool(v&(1ull<<48)),bool(v&(1ull<<49))};
}
// Standard indices, not bit masks. Any additional button index uses the raw event / ButtonState API.
enum class MouseButton : std::uint32_t { left, middle, right, x1, x2, button6, button7, button8, button9, button10, button11, button12, button13, button14, button15, button16, button17, button18, button19, button20, button21, button22, button23, button24, button25, button26, button27, button28, button29, button30, button31, button32 };
enum class EventMode : std::uint8_t { state, events, hybrid };
struct Input { // Fast common-key cache, not the hardware input limit.
    static constexpr std::size_t key_capacity=static_cast<std::size_t>(Key::keyboard_light_up)+1;
    static constexpr std::size_t button_capacity=32;
    std::array<std::uint64_t,(key_capacity+63)/64> keys{}; std::uint32_t buttons{}; std::int32_t x{},y{}; std::int64_t dx{},dy{},wheel_x{},wheel_y{}; bool focused{};
    [[nodiscard]] constexpr bool button(MouseButton b) const noexcept { return button(static_cast<std::uint32_t>(b)); }
    [[nodiscard]] constexpr bool button(std::uint32_t k) const noexcept {return k<button_capacity && (buttons & (std::uint32_t{1}<<k));}
    [[nodiscard]] constexpr bool key(Key k) const noexcept {return k!=Key::unknown && key(static_cast<std::uint32_t>(k));}
    [[nodiscard]] constexpr bool key(std::uint32_t k) const noexcept { return k!=0 && k<key_capacity && (keys[k/64] & (std::uint64_t{1}<<(k%64))); }
    [[nodiscard]] constexpr bool pressed(Key k,const Input& previous) const noexcept {return key(k)&&!previous.key(k);}
    [[nodiscard]] constexpr bool released(Key k,const Input& previous) const noexcept {return !key(k)&&previous.key(k);}
    [[nodiscard]] constexpr bool pressed(MouseButton b,const Input& previous) const noexcept {return button(b)&&!previous.button(b);}
    [[nodiscard]] constexpr bool released(MouseButton b,const Input& previous) const noexcept {return !button(b)&&previous.button(b);}
};
enum class ProgressState : std::uint8_t { none, indeterminate, normal, error, paused };
enum class Attention : std::uint8_t { cancel, brief, until_focused };
enum class SystemCursor : std::uint8_t { arrow, text, wait, crosshair, hand, resize_horizontal, resize_vertical, resize_nwse, resize_nesw, move, forbidden, hidden };
// Straight-alpha pixels in numeric 0xAARRGGBB order, independent of host byte order.
struct ImageView { std::span<const std::uint32_t> pixels; std::uint32_t width{},height{}; [[nodiscard]] constexpr bool valid() const noexcept {return width&&height&&width<=32767&&height<=32767&&pixels.size()==std::uint64_t(width)*height;} };
struct SizeLimits {std::uint32_t min_width{},min_height{},max_width{},max_height{};};
enum class WindowAction : std::uint8_t { move, minimize, maximize, restore, raise, bordered, resizable, always_on_top, fullscreen, opacity, mouse_capture, mouse_passthrough, mouse_confine, focus, accept_files, maximizable, minimizable };
// Native non-client appearance only; never draws the application contents.
enum class Theme : std::uint8_t { system, light, dark };
enum class CornerStyle : std::uint8_t { system, square, rounded, small_rounded };
enum class Backdrop : std::uint8_t { system, none, mica, acrylic, mica_alt };
struct Rgb { std::uint8_t r{},g{},b{}; };
// Rational constraints; zero/zero means no bound.
enum class HitTest : std::uint8_t { normal, draggable, resize_top_left, resize_top, resize_top_right, resize_right, resize_bottom_right, resize_bottom, resize_bottom_left, resize_left };
using HitTestHandler=HitTest(*)(void*,Window,std::int32_t,std::int32_t) noexcept;
struct AspectRatio {std::uint32_t width{},height{};};
struct AspectLimits {AspectRatio minimum{},maximum{};};
struct Rect {std::int32_t x{},y{};std::uint32_t width{},height{};};
struct DisplayInfo {std::uintptr_t id{};Rect bounds{},work_area{};std::uint32_t pixel_width{},pixel_height{};float refresh_hz{},scale{};bool primary{};std::string_view name{};};
struct DisplayMode {std::uint32_t width{},height{},bits_per_pixel{};float refresh_hz{};std::uintptr_t native_id{};bool current{},preferred{};};
using DisplayVisitor=bool(*)(void*,const DisplayInfo&) noexcept;
using ModeVisitor=bool(*)(void*,const DisplayMode&) noexcept;
// Native window metrics. Coordinates follow the backend's desktop coordinate system.
struct WindowMetrics {Rect client{},frame{};float scale{};};
// Desktop coordinates in the same coordinate system as WindowMetrics. Only bits
// in known_buttons are reported by the OS; the rest are not assumed released.
struct GlobalPointer {std::int32_t x{},y{};std::uint32_t buttons{},known_buttons{};[[nodiscard]] constexpr std::optional<bool> button(MouseButton b)const noexcept {auto i=static_cast<std::uint32_t>(b);if(i>=32||!(known_buttons&(std::uint32_t{1}<<i)))return {};return bool(buttons&(std::uint32_t{1}<<i));}};
// File paths are transient UTF-8 views, valid only during the explicitly registered callback.
using DropHandler=void(*)(void*,Window,std::string_view) noexcept;
// Optional per-device raw data, separate from ordinary logical key/mouse events.
// device is a backend-local transient ID matching DeviceInfo::native_id on Win32.
enum class RawKind : std::uint8_t { mouse, keyboard };
enum class RawControl : std::uint8_t { packet, motion, button, key };
struct RawSample {RawKind kind{};std::uintptr_t device{};std::int32_t x{},y{};std::uint32_t code{},flags{};std::int32_t wheel{};bool absolute{},released{};RawControl control{};std::uint32_t native_code{};};
using RawHandler=void(*)(void*,Window,const RawSample&) noexcept;
// UTF-8 preedit; valid only for the call. Empty text ends/clears composition.
// Cursor is the native UTF-16 code-unit index on Win32, not a byte offset.
using CompositionHandler=void(*)(void*,Window,std::string_view,std::uint32_t cursor_utf16) noexcept;
enum class WindowRole : std::uint8_t {normal,popup_menu,tooltip};
enum class GraphicsApi : std::uint8_t { automatic, vulkan, opengl, direct3d12, metal };
struct WindowDesc { std::string_view title="uwf"; std::uint32_t width=1280,height=720; bool visible=true,resizable=true; Theme theme=Theme::system; bool maximizable=true,minimizable=true; GraphicsApi graphics=GraphicsApi::automatic; WindowRole role=WindowRole::normal; Window parent{}; std::int32_t offset_x{},offset_y{}; };
struct WindowState { Window id{}; std::uint32_t width{},height{}; bool close_requested{},visible{}; Input input{}; std::int32_t x{},y{}; std::uint32_t pixel_width{},pixel_height{}; bool minimized{},maximized{},fullscreen{}; };
// Eager, caller-owned views. Data are copied before set_clipboard_formats returns.
struct ClipboardFormat { std::string_view mime; std::span<const std::byte> bytes; };
// Visitor gets a transient MIME string. Return false to stop; do not reenter Platform.
using ClipboardFormatVisitor=bool(*)(void*,std::string_view) noexcept;
struct NativeHandle { Backend backend{}; void* connection{}; std::uintptr_t window{}; std::uintptr_t native_window{}; };
// Mobile: host passes its current native window or CAMetalLayer, on the UI/owner thread.
struct MobileSurface { void* handle{}; std::uint32_t width{},height{}; };
enum class CommandType : std::uint8_t { resize, show, hide, destroy, request_close, window_action };
struct Command { CommandType type{}; Window window{}; std::uint32_t width{},height{}; WindowAction action{}; std::int32_t a{},b{}; };
// Errors are values, not strings or a global/thread-local last-error buffer.
// Asynchronous errors are delivered on the owner thread, outside library locks.
enum class AsyncSource : std::uint8_t { native_event, posted_command };
struct AsyncError { Status status{}; Window window{}; AsyncSource source{}; CommandType command{}; EventType event{}; };
using ErrorHandler = void (*)(void* context, AsyncError error) noexcept;
struct Config { Backend backend=Backend::automatic; EventMode event_mode=EventMode::hybrid; std::size_t event_reserve=256,window_reserve=4,command_reserve=64; bool raw_mouse=false; ErrorHandler error_handler=nullptr; void* error_context=nullptr; bool timestamp_events=true; bool text_input=true; DropHandler drop_handler=nullptr; void* drop_context=nullptr; bool raw_keyboard=false; RawHandler raw_handler=nullptr; void* raw_context=nullptr; CompositionHandler composition_handler=nullptr; void* composition_context=nullptr; bool raw_batch=false; };
namespace detail {
// No throwing allocation, no fixed capacity. Allocates only on growth.
template<class T, std::size_t Inline=0> requires std::is_trivially_copyable_v<T>
class Buffer {
    std::array<T,Inline> inline_{}; T* p_=inline_.data(); std::size_t size_{},cap_=Inline;
    bool local() const noexcept {return p_==inline_.data();}
public:
    Buffer()=default; Buffer(const Buffer&)=delete; Buffer& operator=(const Buffer&)=delete;
    ~Buffer(){ if(!local())delete[] p_; }
    bool reserve(std::size_t n) noexcept {
        if(n<=cap_) return true;
        if(n>static_cast<std::size_t>(PTRDIFF_MAX)/sizeof(T)) return false;
        auto* p=new(std::nothrow) T[n]; if(!p) return false;
        if(size_) std::copy_n(p_,size_,p); if(!local())delete[] p_; p_=p;cap_=n;return true;
    }
    bool push(T t) noexcept { if(size_==cap_){ auto n=cap_>std::numeric_limits<std::size_t>::max()/2?cap_+1:std::max<std::size_t>(8,cap_*2);if(n<=cap_||!reserve(n))return false;} p_[size_++]=t; return true; }
    bool assign(std::span<const T> values) noexcept {if(!reserve(values.size()))return false;if(!values.empty())std::copy(values.begin(),values.end(),p_);size_=values.size();return true;}
    bool append(std::span<const T> values) noexcept { // non-aliasing source
        if(values.size()>static_cast<std::size_t>(PTRDIFF_MAX)/sizeof(T)-size_||!reserve(size_+values.size()))return false;
        if(!values.empty())std::copy(values.begin(),values.end(),p_+size_);size_+=values.size();return true;
    }
    void clear() noexcept {size_=0;}
    void truncate(std::size_t n) noexcept {if(n<size_)size_=n;}
    void erase(std::size_t i) noexcept {if(i<size_){p_[i]=p_[--size_];}}
    std::span<T> view() noexcept {return {p_,size_};} std::span<const T> view() const noexcept {return {p_,size_};}
    std::size_t size() const noexcept{return size_;} T& operator[](std::size_t i) noexcept{return p_[i];}
    void swap(Buffer& b) noexcept {
        if(this==&b)return;
        if(local()&&b.local()){
            if(!b.size_)std::copy_n(p_,size_,b.p_);
            else if(!size_)std::copy_n(b.p_,b.size_,p_);
            else for(std::size_t i=0;i<std::max(size_,b.size_);++i)std::swap(inline_[i],b.inline_[i]);
            std::swap(size_,b.size_);return;
        }
        if(!local()&&!b.local()){std::swap(p_,b.p_);std::swap(size_,b.size_);std::swap(cap_,b.cap_);return;}
        if(!local()){b.swap(*this);return;}
        std::copy_n(p_,size_,b.inline_.data());p_=b.p_;cap_=b.cap_;b.p_=b.inline_.data();b.cap_=Inline;std::swap(size_,b.size_);
    }
};
struct Record { WindowState state{}; std::uintptr_t native{}; std::array<std::int64_t,8> native_saved{}; std::uintptr_t icon{},cursor{}; bool cursor_override{},cursor_owned{}; SizeLimits limits{}; std::uint16_t high_surrogate{}; bool mouse_inside{},confined{},passthrough{},passthrough_layered{},native_bordered=true,native_resizable=true,native_maximizable=true,native_minimizable=true; Theme theme=Theme::system; AspectLimits aspect{}; Window transient_parent{}; HitTestHandler hit_test{}; void* hit_context{}; bool modal{},relative_active{},text_enabled=true,modal_restore_enabled{}; WindowRole role=WindowRole::normal; };
enum class AppearanceAttribute : std::uint8_t { theme, caption_color, caption_text_color, border_color, corners, backdrop };
struct NativeOps;
struct NullMutex { void lock() noexcept {} void unlock() noexcept {} };
using CommandMutex = std::conditional_t<threading_enabled, std::mutex, NullMutex>;
using SnapshotMutex = std::conditional_t<snapshots_enabled && threading_enabled, std::mutex, NullMutex>;
}
class Platform {
    friend struct detail::NativeOps;
    Config config_{}; Backend backend_=Backend::headless; bool initialized_{};
    std::thread::id owner_{}; Window next_=1; void* native_{};
    detail::Buffer<detail::Record,4> windows_; detail::Buffer<Event,256> events_;
    detail::Buffer<Command,threading_enabled?64:0> pending_,draining_; [[no_unique_address]] detail::CommandMutex command_mutex_;
    std::atomic<bool> pending_ready_{false};
    [[no_unique_address]] detail::SnapshotMutex snapshot_mutex_; detail::Buffer<WindowState,snapshots_enabled?4:0> snapshots_;
    bool accepting_{};
    // Native wake resources only allocated when threading is enabled. Protected by command_mutex_.
    std::intptr_t wake_read_=-1,wake_write_=-1; bool waiting_{};
    // Points only to a local status during an active poll, never stores a last error.
    Status* active_poll_error_{};
    void report_async(AsyncError) noexcept;
    void reset_frame() noexcept;
    Status pump() noexcept;
    Status pump_slow() noexcept;
    [[nodiscard]] bool idle_headless() const noexcept {
        if constexpr(snapshots_enabled) return false;
        else {
            if(backend_!=Backend::headless) return false;
            if constexpr(threading_enabled) return !pending_ready_.load(std::memory_order_acquire);
            else return true;
        }
    }
    detail::Record* find(Window) noexcept;
    Status check() const noexcept;
    Status publish() noexcept;
    Status emit(Event) noexcept;
    Status emit(detail::Record&,Event) noexcept;
    Status execute(Command) noexcept;
    Status appearance(Window,detail::AppearanceAttribute,std::uint32_t) noexcept;
public:
    Platform()=default; Platform(const Platform&)=delete; Platform& operator=(const Platform&)=delete;
    // Explicit shutdown on owner thread is required before destruction.
    ~Platform()=default;
    [[nodiscard]] Status init(Config={}) noexcept;
    [[nodiscard]] Status shutdown() noexcept;
    [[nodiscard]] Result<Window> create(WindowDesc={}) noexcept;
    [[nodiscard]] Status destroy(Window) noexcept;
    [[nodiscard]] Status resize(Window,std::uint32_t,std::uint32_t) noexcept;
    [[nodiscard]] Status show(Window,bool=true) noexcept;
    [[nodiscard]] Status title(Window,std::string_view) noexcept;
    // a,b are coordinates for move, a is bool for flag operations, or opacity in 0..1000.
    [[nodiscard]] Status window_action(Window,WindowAction,std::int32_t a=0,std::int32_t b=0) noexcept;
    // Owner-thread native settings. Unsupported options return a typed error.
    [[nodiscard]] Status set_resizable(Window w,bool enabled) noexcept {return window_action(w,WindowAction::resizable,enabled);}
    [[nodiscard]] Status set_maximizable(Window w,bool enabled) noexcept {return window_action(w,WindowAction::maximizable,enabled);}
    [[nodiscard]] Status set_minimizable(Window w,bool enabled) noexcept {return window_action(w,WindowAction::minimizable,enabled);}
    [[nodiscard]] Status set_theme(Window,Theme) noexcept;
    [[nodiscard]] Status set_caption_color(Window,std::optional<Rgb> = std::nullopt) noexcept;
    [[nodiscard]] Status set_caption_text_color(Window,std::optional<Rgb> = std::nullopt) noexcept;
    [[nodiscard]] Status set_border_color(Window,std::optional<Rgb> = std::nullopt) noexcept;
    [[nodiscard]] Status set_corner_style(Window,CornerStyle) noexcept;
    [[nodiscard]] Status set_backdrop(Window,Backdrop) noexcept;
    [[nodiscard]] Status set_icon(Window,ImageView) noexcept;
    [[nodiscard]] Status set_cursor(Window,SystemCursor) noexcept;
    [[nodiscard]] Status set_cursor(Window,ImageView,std::uint32_t hot_x,std::uint32_t hot_y) noexcept;
    [[nodiscard]] Status flash(Window,Attention=Attention::brief) noexcept;
    [[nodiscard]] Status taskbar_progress(Window,ProgressState,std::uint32_t permille=0) noexcept;
    [[nodiscard]] Status displays(DisplayVisitor,void* context=nullptr) noexcept;
    [[nodiscard]] Status display_modes(std::uintptr_t display,ModeVisitor,void* context=nullptr) noexcept;
    [[nodiscard]] Result<WindowMetrics> metrics(Window) noexcept;
    // Cold, explicit queries; no monitor polling in update(). IDs are transient.
    [[nodiscard]] Result<DisplayCapabilities> display_capabilities(std::uintptr_t display) noexcept;
    [[nodiscard]] Result<std::uintptr_t> window_display(Window) noexcept;
    [[nodiscard]] Status center_window(Window,std::uintptr_t display=0) noexcept;
    // Explicit temporary desktop mode change. No automatic changes during create/update.
    [[nodiscard]] Status set_display_mode(std::uintptr_t display,const DisplayMode&) noexcept;
    // Explicit OS-wide HDR setting, where a native HDR-specific API exists.
    [[nodiscard]] Status set_display_hdr(std::uintptr_t display,bool enabled) noexcept;
    [[nodiscard]] Status restore_display_mode(std::uintptr_t display,const DisplayMode& original) noexcept {return set_display_mode(display,original);}
    [[nodiscard]] Status set_fullscreen(Window w,bool enabled) noexcept {return window_action(w,WindowAction::fullscreen,enabled);}
    [[nodiscard]] Status set_bordered(Window w,bool enabled) noexcept {return window_action(w,WindowAction::bordered,enabled);}
    [[nodiscard]] Status set_always_on_top(Window w,bool enabled) noexcept {return window_action(w,WindowAction::always_on_top,enabled);}
    // UTF-8 clipboard text; size excludes terminating NUL. Empty destination queries required bytes.
    // No implicit allocation in the public API. Unsupported backends return an error.
    [[nodiscard]] Status set_clipboard(std::string_view) noexcept;
    [[nodiscard]] Status set_text_input_rect(Window,Rect) noexcept;
    // Controls per-window Unicode and composition delivery; not a soft-keyboard/IME activation API.
    [[nodiscard]] Status set_text_input_enabled(Window,bool) noexcept;
    [[nodiscard]] Result<bool> text_input_enabled(Window) noexcept;
    [[nodiscard]] Result<Window> transient_parent(Window) noexcept;
    [[nodiscard]] Result<WindowRole> window_role(Window) noexcept;
    // XCB: starts asynchronous transfer; pump events before reading. Other supported platforms read directly.
    [[nodiscard]] Status request_clipboard() noexcept;
    [[nodiscard]] Result<std::size_t> clipboard(std::span<char> destination={}) noexcept;
    [[nodiscard]] Status size_limits(Window,SizeLimits) noexcept;
    // Constraints apply to user resizing; native window manager controls layout.
    [[nodiscard]] Status aspect_limits(Window,AspectLimits) noexcept;
    [[nodiscard]] Result<AspectLimits> aspect_limits(Window) noexcept;
    // Transient owner (not a reparented embedded child); zero removes ownership.
    [[nodiscard]] Status set_transient_parent(Window,Window parent=0) noexcept;
    [[nodiscard]] Status set_modal(Window,bool) noexcept;
    [[nodiscard]] Status keyboard_grab(Window,bool) noexcept;
    // Native alpha-mask shape, only on undecorated windows; nullopt restores default.
    [[nodiscard]] Status set_window_shape(Window,std::optional<ImageView>,std::uint8_t alpha_threshold=1) noexcept;
    // Callback may run synchronously inside OS calls; do not mutate the Platform from it.
    [[nodiscard]] Status set_hit_test(Window,HitTestHandler,void* context=nullptr) noexcept;
    // Inhibit the display screensaver for this Platform, not system-wide settings.
    [[nodiscard]] Status inhibit_screensaver(bool) noexcept;
    [[nodiscard]] Result<Rect> safe_area(Window) noexcept;
    // Raw profile bytes. Empty destination queries size; no automatic color conversion.
    [[nodiscard]] Result<std::size_t> window_icc_profile(Window,std::span<std::byte> destination={}) noexcept;
    // Multiple MIME offers are published together. X11 retrieval is asynchronous.
    [[nodiscard]] Status set_clipboard_formats(std::span<const ClipboardFormat>) noexcept;
    // XCB: request TARGETS then poll until clipboard_formats succeeds. Other desktop backends query directly.
    [[nodiscard]] Status request_clipboard_formats() noexcept;
    [[nodiscard]] Status clipboard_formats(ClipboardFormatVisitor,void* context=nullptr) noexcept;
    // Arbitrary clipboard payload; replaces the current offer.
    [[nodiscard]] Status set_clipboard_data(std::string_view mime,std::span<const std::byte>) noexcept;
    [[nodiscard]] Status request_clipboard_data(std::string_view mime) noexcept;
    [[nodiscard]] Result<std::size_t> clipboard_data(std::string_view mime,std::span<std::byte> destination={}) noexcept;
    // Requires Config::raw_mouse; foreground-only, automatically released on focus loss.
    [[nodiscard]] Status set_relative_mouse_mode(Window,bool) noexcept;
    [[nodiscard]] Result<bool> relative_mouse_mode(Window) noexcept;
    [[nodiscard]] Result<GlobalPointer> global_pointer() noexcept;
    [[nodiscard]] Status warp_global_pointer(std::int32_t x,std::int32_t y) noexcept;
    [[nodiscard]] Status warp_cursor(Window,std::int32_t x,std::int32_t y) noexcept;
    [[nodiscard]] Status attach_surface(Window,MobileSurface) noexcept;
    [[nodiscard]] Status detach_surface(Window) noexcept;
    // Host lifecycle/input forwarding on mobile; owner-thread only.
    [[nodiscard]] Status feed_mobile_event(Event) noexcept;
    [[nodiscard]] Status wait(std::uint32_t milliseconds=std::numeric_limits<std::uint32_t>::max()) noexcept;
    [[nodiscard]] Status begin_frame() noexcept;
    [[nodiscard]] Status poll() noexcept;
    // Reset per-frame deltas, pump events/commands, publish snapshots.
    [[nodiscard]] Status update() noexcept;
    // true = open, false = normal close/destroy during update; unexpected = error.
    [[nodiscard]] Result<bool> update(Window) noexcept;
    // Owner-thread view: invalidated by next mutating owner call.
    [[nodiscard]] std::span<const Event> events() const noexcept {return events_.view();}
    [[nodiscard]] Result<WindowState> state(Window) noexcept;
    // Owner-only read-only view, valid until the next mutating owner call.
    [[nodiscard]] Result<const WindowState*> state_view(Window) noexcept;
    [[nodiscard]] Result<NativeHandle> native_handle(Window) noexcept;
    [[nodiscard]] Backend backend() const noexcept {return backend_;}
    // Thread-safe when UWF_THREADING=1; otherwise unsupported. Enqueue only.
    // Async failures delivered by handler or returned by poll/update.
    [[nodiscard]] Status post(Command) noexcept;
    // Thread-safe copy of last published state when UWF_SNAPSHOTS=1; otherwise unsupported.
    [[nodiscard]] Result<WindowState> snapshot(Window) noexcept;
    // Synthetic input for deterministic headless tests, owner only.
    [[nodiscard]] Status inject(Event) noexcept;
    // Same semantics as sequential inject, stops at the first failure (prefix applied).
    [[nodiscard]] Status inject_batch(std::span<const Event>) noexcept;
};
// Pure compile-time event policy; useful in custom pipelines, no runtime dispatch.
template<EventMode M, EventType E> inline constexpr bool retain_event = M==EventMode::events || E==EventType::close_requested || E==EventType::resized || E==EventType::moved || E==EventType::focus_gained || E==EventType::focus_lost || E==EventType::text || E==EventType::minimized || E==EventType::maximized || E==EventType::restored || E==EventType::pixel_resized || E==EventType::surface_lost || E==EventType::surface_available || E==EventType::shown || E==EventType::hidden || E==EventType::fullscreen_changed || (M==EventMode::hybrid && (E==EventType::key_down || E==EventType::key_up || E==EventType::mouse_down || E==EventType::mouse_up));
}
