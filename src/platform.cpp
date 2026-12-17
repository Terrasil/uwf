#include <uwf/reflection.hpp>
#include "native.hpp"
#include <chrono>
#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif
namespace uwf {
using detail::NativeOps;
namespace {constexpr Status fail(Error e){return {e};} constexpr bool dimensions(std::uint32_t w,std::uint32_t h){return w&&h&&w<=32767&&h<=32767;}
std::int64_t sat(std::int64_t x,std::int32_t y){if(y>0&&x>INT64_MAX-y)return INT64_MAX;if(y<0&&x<INT64_MIN-y)return INT64_MIN;return x+y;}
}
detail::Record* Platform::find(Window w) noexcept {const auto n=windows_.size();for(std::size_t i=0;i<n;++i)if(windows_[i].state.id==w)return &windows_[i];return nullptr;}
Status Platform::check() const noexcept {if(!initialized_)return fail(Error::not_initialized);if constexpr(threading_enabled) {if(owner_!=std::this_thread::get_id())return fail(Error::wrong_thread);}return {};}
Status Platform::init(Config c) noexcept {
    if(initialized_)return fail(Error::already_initialized);
    config_=c;if constexpr(threading_enabled)owner_=std::this_thread::get_id();backend_=c.backend;
    if(backend_==Backend::automatic){
#if defined(UWF_NATIVE_WIN32)
    backend_=Backend::win32;
#elif defined(UWF_NATIVE_XCB)
    backend_=Backend::xcb;
#elif defined(UWF_NATIVE_WAYLAND)
    backend_=Backend::wayland;
#elif defined(UWF_NATIVE_COCOA)
    backend_=Backend::cocoa;
#elif defined(UWF_NATIVE_ANDROID)
    backend_=Backend::android;
#elif defined(UWF_NATIVE_UIKIT)
    backend_=Backend::uikit;
#else
    backend_=Backend::headless;
#endif
    }
    if(backend_!=Backend::headless
#if defined(UWF_NATIVE_WIN32)
    &&backend_!=Backend::win32
#elif defined(UWF_NATIVE_XCB)
    &&backend_!=Backend::xcb
#elif defined(UWF_NATIVE_WAYLAND)
    &&backend_!=Backend::wayland
#elif defined(UWF_NATIVE_COCOA)
    &&backend_!=Backend::cocoa
#elif defined(UWF_NATIVE_ANDROID)
    &&backend_!=Backend::android
#elif defined(UWF_NATIVE_UIKIT)
    &&backend_!=Backend::uikit
#endif
    )return fail(Error::unsupported);
    if(c.raw_keyboard&&backend_!=Backend::win32&&backend_!=Backend::xcb&&backend_!=Backend::headless)return fail(Error::unsupported);
    if(c.composition_handler&&backend_!=Backend::win32&&backend_!=Backend::headless)return fail(Error::unsupported);
    if(!windows_.reserve(c.window_reserve)||!events_.reserve(c.event_reserve))return fail(Error::out_of_memory);
    if constexpr(threading_enabled) if(!pending_.reserve(c.command_reserve)||!draining_.reserve(c.command_reserve))return fail(Error::out_of_memory);
    if constexpr(snapshots_enabled) if(!snapshots_.reserve(c.window_reserve))return fail(Error::out_of_memory);
    if constexpr(threading_enabled){if(auto s=NativeOps::wake_init(*this);!s)return s;}
    if(backend_!=Backend::headless){auto s=NativeOps::init(*this);if(!s){if constexpr(threading_enabled)NativeOps::wake_shutdown(*this);return s;}}
    initialized_=true; if constexpr(threading_enabled){std::lock_guard lock(command_mutex_);accepting_=true;}return {};
}
Status Platform::shutdown() noexcept {if(auto s=check();!s)return s;if(active_poll_error_)return fail(Error::reentrant_call);if constexpr(threading_enabled){std::lock_guard lock(command_mutex_);accepting_=false;pending_.clear();pending_ready_.store(false,std::memory_order_relaxed);draining_.clear();}while(windows_.size()){auto s=destroy(windows_[windows_.size()-1].state.id);if(!s)return s;}if(backend_!=Backend::headless)NativeOps::shutdown(*this);if constexpr(threading_enabled)NativeOps::wake_shutdown(*this);initialized_=false;events_.clear();if constexpr(snapshots_enabled){std::lock_guard lock(snapshot_mutex_);snapshots_.clear();}return {};}
Result<Window> Platform::create(WindowDesc d) noexcept {if(auto s=check();!s)return std::unexpected(s);if(!dimensions(d.width,d.height)||d.title.find('\0')!=std::string_view::npos||d.theme>Theme::dark||d.graphics>GraphicsApi::metal)return std::unexpected(fail(Error::invalid_argument));if(d.graphics==GraphicsApi::metal&&backend_!=Backend::cocoa&&backend_!=Backend::uikit)return std::unexpected(fail(Error::unsupported));if(d.graphics==GraphicsApi::direct3d12&&backend_!=Backend::win32)return std::unexpected(fail(Error::unsupported));if(d.graphics==GraphicsApi::opengl&&(!UWF_OPENGL||backend_==Backend::headless||backend_==Backend::uikit))return std::unexpected(fail(Error::unsupported));if(backend_!=Backend::win32&&backend_!=Backend::cocoa&&(d.theme!=Theme::system||!d.maximizable||!d.minimizable))return std::unexpected(fail(Error::unsupported));if(d.role>WindowRole::tooltip)return std::unexpected(fail(Error::invalid_argument));
if(d.role!=WindowRole::normal){
    if(!d.parent||!find(d.parent))return std::unexpected(fail(Error::invalid_window));
    if(backend_!=Backend::win32)return std::unexpected(fail(Error::unsupported));
    d.resizable=d.maximizable=d.minimizable=false;
}else if(d.parent||d.offset_x||d.offset_y)return std::unexpected(fail(Error::invalid_argument));
if(next_==0)return std::unexpected(fail(Error::id_exhausted));auto id=next_++;if(!windows_.push({{id,d.width,d.height,false,d.visible,{}},0}))return std::unexpected(fail(Error::out_of_memory));auto r=&windows_[windows_.size()-1];r->state.pixel_width=d.width;r->state.pixel_height=d.height;r->native_resizable=d.resizable;r->native_maximizable=d.maximizable;r->native_minimizable=d.minimizable;r->theme=d.theme;r->text_enabled=config_.text_input;r->role=d.role;r->transient_parent=d.parent;r->native_bordered=d.role==WindowRole::normal;if(backend_!=Backend::headless){auto n=NativeOps::create(*this,id,d);if(!n){windows_.erase(windows_.size()-1);return std::unexpected(n.error());}r->native=*n;if(backend_==Backend::android||backend_==Backend::uikit){r->state.pixel_width=r->state.pixel_height=0;r->state.visible=false;}}return id;}
Status Platform::destroy(Window w) noexcept {
    if(auto s=check();!s)return s;
    if(!find(w))return fail(Error::invalid_window);
    // Owned popups are destroyed first; regular transient windows are detached.
    // Re-find after recursive deletion because the packed window array may move.
    for(;;){
        Window popup{};
        for(auto& child:windows_.view())if(child.transient_parent==w&&child.role!=WindowRole::normal){popup=child.state.id;break;}
        if(!popup)break;if(auto s=destroy(popup);!s)return s;
    }
    for(auto& child:windows_.view())if(child.transient_parent==w){if(auto s=set_transient_parent(child.state.id,0);!s)return s;}
    for(std::size_t i=0;i<windows_.size();++i)if(windows_[i].state.id==w){
        auto& r=windows_[i];if(r.modal){if(auto s=set_modal(w,false);!s)return s;}
        if(backend_!=Backend::headless){
            if(r.relative_active){if(auto s=NativeOps::relative(*this,r.native,false);!s)return s;}
            if(auto s=NativeOps::destroy(*this,r.native);!s)return s;
        }
        windows_.erase(i);return {};
    }
    return fail(Error::invalid_window);
}
Status Platform::resize(Window w,std::uint32_t x,std::uint32_t y) noexcept {if(auto s=check();!s)return s;auto r=find(w);if(!r)return fail(Error::invalid_window);if(!dimensions(x,y))return fail(Error::invalid_argument);if(backend_!=Backend::headless)return NativeOps::resize(*this,r->native,x,y);r->state.pixel_width=x;r->state.pixel_height=y;return emit({EventType::resized,w,0,static_cast<int>(x),static_cast<int>(y)});}
Status Platform::show(Window w,bool b) noexcept {if(auto s=check();!s)return s;auto r=find(w);if(!r)return fail(Error::invalid_window);if(!b&&r->modal){if(auto s=set_modal(w,false);!s)return s;}if(backend_!=Backend::headless){if(!b&&r->relative_active){if(auto s=NativeOps::relative(*this,r->native,false);!s)return s;}auto s=NativeOps::show(*this,r->native,b);if(!s)return s;}r->state.visible=b;return {};}
Status Platform::title(Window w,std::string_view t) noexcept {if(auto s=check();!s)return s;auto r=find(w);if(!r)return fail(Error::invalid_window);if(t.find('\0')!=std::string_view::npos)return fail(Error::invalid_argument);return backend_==Backend::headless?Status{}:NativeOps::title(*this,r->native,t);}
Status Platform::emit(Event e) noexcept {auto* r=find(e.window);if(!r)return fail(Error::invalid_window);return emit(*r,e);}
Status Platform::emit(detail::Record& record,Event e) noexcept {auto* r=&record;auto& i=r->state.input;

bool retain=true;switch(e.type){
case EventType::text:retain=r->text_enabled;break;
case EventType::key_down:case EventType::key_up:if(e.code&&e.code<Input::key_capacity){auto& b=i.keys[e.code/64];auto mask=std::uint64_t{1}<<(e.code%64);if(e.type==EventType::key_down)b|=mask;else b&=~mask;}retain=config_.event_mode!=EventMode::state;break;
case EventType::mouse_down:case EventType::mouse_up:i.x=e.a;i.y=e.b;if(e.code<Input::button_capacity){auto mask=std::uint32_t{1}<<e.code;if(e.type==EventType::mouse_down)i.buttons|=mask;else i.buttons&=~mask;}retain=config_.event_mode!=EventMode::state;break;
case EventType::mouse_move:i.x=e.a;i.y=e.b;retain=config_.event_mode==EventMode::events;break;
case EventType::raw_mouse:i.dx=sat(i.dx,e.a);i.dy=sat(i.dy,e.b);retain=config_.event_mode==EventMode::events;break;
case EventType::scroll:i.wheel_x=sat(i.wheel_x,e.a);i.wheel_y=sat(i.wheel_y,e.b);retain=config_.event_mode==EventMode::events;break;
case EventType::close_requested:r->state.close_requested=true;break;
case EventType::resized:if(e.a>=0&&e.b>=0){r->state.width=e.a;r->state.height=e.b;}break;
case EventType::moved:r->state.x=e.a;r->state.y=e.b;break;
case EventType::pixel_resized:if(e.a>=0&&e.b>=0){r->state.pixel_width=e.a;r->state.pixel_height=e.b;}break;
case EventType::minimized:r->state.minimized=true;r->state.maximized=false;break;
case EventType::maximized:r->state.maximized=true;r->state.minimized=false;break;
case EventType::restored:r->state.minimized=r->state.maximized=false;break;
case EventType::fullscreen_changed:r->state.fullscreen=e.a!=0;break;
case EventType::shown:r->state.visible=true;break;
case EventType::hidden:r->state.visible=false;break;
case EventType::surface_lost:r->state.pixel_width=r->state.pixel_height=0;r->state.visible=false;break;
case EventType::surface_available:r->state.visible=true;break;
case EventType::focus_gained:i.focused=true;break;
case EventType::focus_lost:i.focused=false;i.keys.fill(0);i.buttons=0;break;
default:break;}
if(!retain)return {};if(config_.timestamp_events&&!e.time_ns)e.time_ns=static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());return events_.push(e)?Status{}:fail(Error::out_of_memory);}
Status Platform::inject(Event e) noexcept {if(auto s=check();!s)return s;if(backend_!=Backend::headless)return fail(Error::unsupported);return emit(e);}
Status Platform::inject_batch(std::span<const Event> batch) noexcept {
    if(auto s=check();!s)return s;
    if(backend_!=Backend::headless)return fail(Error::unsupported);
    detail::Record* record=nullptr;
    for(auto e:batch){
        if(!record||record->state.id!=e.window)record=find(e.window);
        if(!record)return fail(Error::invalid_window);
        if(auto s=emit(*record,e);!s)return s;
    }
    return {};
}
Status Platform::post(Command c) noexcept {
    if constexpr(!threading_enabled)return fail(Error::unsupported);
    else {
        std::lock_guard lock(command_mutex_);
        if(!accepting_)return fail(Error::not_initialized);
        const bool was_empty=pending_.size()==0;
        if(!pending_.push(c))return fail(Error::out_of_memory);
        if(was_empty){
            // Wake only an armed waiter; continuously rendering apps pay no syscall here.
            if(waiting_){if(auto s=NativeOps::wake_signal(*this);!s){pending_.erase(pending_.size()-1);return s;}}
            pending_ready_.store(true,std::memory_order_release);
        }
        return {};
    }
}
Status Platform::execute(Command c) noexcept {switch(c.type){case CommandType::resize:return resize(c.window,c.width,c.height);case CommandType::show:return show(c.window,true);case CommandType::hide:return show(c.window,false);case CommandType::destroy:return destroy(c.window);case CommandType::request_close:return emit({EventType::close_requested,c.window});case CommandType::window_action:return window_action(c.window,c.action,c.a,c.b);}return fail(Error::invalid_argument);}
Status Platform::publish() noexcept {
    if constexpr(snapshots_enabled){
        std::lock_guard lock(snapshot_mutex_);
        if(!snapshots_.reserve(windows_.size()))return fail(Error::out_of_memory);
        snapshots_.clear();for(auto& w:windows_.view())if(!snapshots_.push(w.state))return fail(Error::out_of_memory);
    }
    return {};
}
void Platform::report_async(AsyncError error) noexcept {
    if(config_.error_handler) {
        config_.error_handler(config_.error_context,error);
    } else if(active_poll_error_ && *active_poll_error_) {
        *active_poll_error_=error.status;
    }
}
void Platform::reset_frame() noexcept {
    events_.clear();
    const auto n=windows_.size();for(std::size_t k=0;k<n;++k){auto& i=windows_[k].state.input;i.dx=i.dy=i.wheel_x=i.wheel_y=0;}
}
Status Platform::begin_frame() noexcept {
    if(auto s=check();!s)return s;
    if(active_poll_error_)return fail(Error::reentrant_call);
    reset_frame();return {};
}
Status Platform::pump() noexcept {
    if(active_poll_error_)return fail(Error::reentrant_call);
    if(idle_headless())return {};
    return pump_slow();
}
Status Platform::pump_slow() noexcept {
    Status async_error{};
    active_poll_error_=&async_error;
    if constexpr(threading_enabled){
        if(pending_ready_.load(std::memory_order_acquire)){
            {std::lock_guard lock(command_mutex_);pending_.swap(draining_);pending_ready_.store(false,std::memory_order_relaxed);}
            for(auto c:draining_.view()) {
                if(auto s=execute(c);!s)report_async({s,c.window,AsyncSource::posted_command,c.type,{}});
            }
            draining_.clear();
        }
    }
    Status native_status{};
    if(backend_!=Backend::headless)native_status=NativeOps::poll(*this);
    auto published=publish();
    active_poll_error_=nullptr;
    if(!native_status)return native_status;
    if(!async_error)return async_error;
    return published;
}
Status Platform::poll() noexcept {
    if(auto s=check();!s)return s;
    return pump();
}
Status Platform::update() noexcept {
    if(auto s=check();!s)return s;
    if(active_poll_error_)return fail(Error::reentrant_call);
    reset_frame();return pump();
}
Result<bool> Platform::update(Window window) noexcept {
    if(auto s=check();!s)return std::unexpected(s);
    if(active_poll_error_)return std::unexpected(fail(Error::reentrant_call));
    auto* before=find(window);
    if(!before)return std::unexpected(fail(Error::invalid_window));
    if(before->state.close_requested)return false;
    if(idle_headless()){
        // No native messages, pending commands or snapshots: the validated
        // record cannot move. Avoid an additional traversal for one window.
        if(windows_.size()==1){events_.clear();auto& i=before->state.input;i.dx=i.dy=i.wheel_x=i.wheel_y=0;}
        else reset_frame();
        return true;
    }
    reset_frame();
    if(auto s=pump_slow();!s)return std::unexpected(s);
    auto* after=find(window);
    return after && !after->state.close_requested;
}
Result<WindowState> Platform::state(Window w) noexcept {if(auto s=check();!s)return std::unexpected(s);auto r=find(w);if(!r)return std::unexpected(fail(Error::invalid_window));return r->state;}
Result<const WindowState*> Platform::state_view(Window w) noexcept {if(auto s=check();!s)return std::unexpected(s);auto* r=find(w);if(!r)return std::unexpected(fail(Error::invalid_window));return &r->state;}
Result<WindowState> Platform::snapshot(Window w) noexcept {
    if constexpr(!snapshots_enabled)return std::unexpected(fail(Error::unsupported));
    else {std::lock_guard lock(snapshot_mutex_);for(auto& s:snapshots_.view())if(s.id==w)return s;return std::unexpected(fail(Error::invalid_window));}
}
Result<NativeHandle> Platform::native_handle(Window w) noexcept {if(auto s=check();!s)return std::unexpected(s);auto r=find(w);if(!r)return std::unexpected(fail(Error::invalid_window));return NativeHandle{backend_,backend_==Backend::headless?nullptr:NativeOps::connection(*this),backend_==Backend::headless?r->native:NativeOps::surface_handle(*this,r->native),r->native};}
}

namespace uwf {
namespace {
constexpr std::uint32_t color_value(std::optional<Rgb> c) noexcept {
    return c ? std::uint32_t(c->r)|(std::uint32_t(c->g)<<8)|(std::uint32_t(c->b)<<16) : 0xffffffffu;
}
}
Status Platform::appearance(Window w,detail::AppearanceAttribute a,std::uint32_t value) noexcept {
    if(auto s=check();!s)return s;
    auto* r=find(w);if(!r)return fail(Error::invalid_window);
    if(backend_==Backend::headless)return fail(Error::unsupported);
    return NativeOps::appearance(*this,r->native,a,value);
}
Status Platform::set_theme(Window w,Theme theme) noexcept {
    if(theme>Theme::dark)return fail(Error::invalid_argument);
    return appearance(w,detail::AppearanceAttribute::theme,static_cast<std::uint32_t>(theme));
}
Status Platform::set_caption_color(Window w,std::optional<Rgb> c) noexcept {return appearance(w,detail::AppearanceAttribute::caption_color,color_value(c));}
Status Platform::set_caption_text_color(Window w,std::optional<Rgb> c) noexcept {return appearance(w,detail::AppearanceAttribute::caption_text_color,color_value(c));}
Status Platform::set_border_color(Window w,std::optional<Rgb> c) noexcept {return appearance(w,detail::AppearanceAttribute::border_color,color_value(c));}
Status Platform::set_corner_style(Window w,CornerStyle c) noexcept {
    if(c>CornerStyle::small_rounded)return fail(Error::invalid_argument);
    return appearance(w,detail::AppearanceAttribute::corners,static_cast<std::uint32_t>(c));
}
Status Platform::set_backdrop(Window w,Backdrop b) noexcept {
    if(b>Backdrop::mica_alt)return fail(Error::invalid_argument);
    return appearance(w,detail::AppearanceAttribute::backdrop,static_cast<std::uint32_t>(b));
}
Status Platform::window_action(Window w,WindowAction a,std::int32_t x,std::int32_t y) noexcept {
    if(auto s=check();!s)return s;auto* r=find(w);if(!r)return fail(Error::invalid_window);
    if(r->role!=WindowRole::normal&&(a==WindowAction::fullscreen||a==WindowAction::bordered||a==WindowAction::resizable||a==WindowAction::maximizable||a==WindowAction::minimizable||a==WindowAction::maximize||a==WindowAction::minimize||(r->role==WindowRole::tooltip&&a==WindowAction::focus)))return fail(Error::unsupported);
    if(a==WindowAction::opacity&&(x<0||x>1000))return fail(Error::invalid_argument);
    if(backend_!=Backend::headless){auto s=NativeOps::action(*this,r->native,a,x,y);if(!s)return s;return {};}
    switch(a){case WindowAction::move:return emit({EventType::moved,w,0,x,y});case WindowAction::minimize:return emit({EventType::minimized,w});case WindowAction::maximize:return emit({EventType::maximized,w});case WindowAction::restore:return emit({EventType::restored,w});case WindowAction::fullscreen:r->state.fullscreen=x!=0;return {};default:return fail(Error::unsupported);}
}
Status Platform::attach_surface(Window w,MobileSurface s) noexcept {if(auto e=check();!e)return e;if(!find(w))return fail(Error::invalid_window);if(!s.handle||!dimensions(s.width,s.height))return fail(Error::invalid_argument);if(backend_!=Backend::android&&backend_!=Backend::uikit)return fail(Error::unsupported);return NativeOps::attach(*this,w,s);}
Status Platform::detach_surface(Window w) noexcept {if(auto e=check();!e)return e;if(!find(w))return fail(Error::invalid_window);if(backend_!=Backend::android&&backend_!=Backend::uikit)return fail(Error::unsupported);return NativeOps::detach(*this,w);}
Status Platform::feed_mobile_event(Event e) noexcept {if(auto s=check();!s)return s;if(backend_!=Backend::android&&backend_!=Backend::uikit)return fail(Error::unsupported);if(e.type==EventType::surface_lost||e.type==EventType::surface_available)return fail(Error::invalid_argument);return emit(e);}
Status Platform::wait(std::uint32_t ms) noexcept {
    if(auto s=check();!s)return s;
    if(active_poll_error_)return fail(Error::reentrant_call);
    if(backend_==Backend::android||backend_==Backend::uikit)return fail(Error::unsupported);
    if constexpr(threading_enabled){
        std::lock_guard lock(command_mutex_);
        if(pending_ready_.load(std::memory_order_acquire))return {};
        waiting_=true;
    }
    auto s=backend_==Backend::headless?NativeOps::wait_headless(*this,ms):NativeOps::wait(*this,ms);
    if constexpr(threading_enabled){std::lock_guard lock(command_mutex_);waiting_=false;NativeOps::wake_reset(*this);}
    return s;
}
}

namespace uwf {
Status Platform::set_icon(Window w,ImageView img) noexcept {if(auto s=check();!s)return s;auto* r=find(w);if(!r)return {Error::invalid_window};if(!img.valid())return {Error::invalid_argument};return backend_==Backend::headless?Status{}:NativeOps::icon(*this,r->native,img);}
Status Platform::set_cursor(Window w,SystemCursor c) noexcept {if(auto s=check();!s)return s;auto* r=find(w);if(!r)return {Error::invalid_window};if(c>SystemCursor::hidden)return {Error::invalid_argument};return backend_==Backend::headless?Status{}:NativeOps::cursor(*this,r->native,c);}
Status Platform::set_cursor(Window w,ImageView img,std::uint32_t x,std::uint32_t y) noexcept {if(auto s=check();!s)return s;auto* r=find(w);if(!r)return {Error::invalid_window};if(!img.valid()||x>=img.width||y>=img.height)return {Error::invalid_argument};return backend_==Backend::headless?Status{}:NativeOps::cursor(*this,r->native,img,x,y);}
Status Platform::flash(Window w,Attention a) noexcept {if(auto s=check();!s)return s;auto* r=find(w);if(!r)return {Error::invalid_window};if(a>Attention::until_focused)return {Error::invalid_argument};return backend_==Backend::headless?Status{}:NativeOps::flash(*this,r->native,a);}
Status Platform::size_limits(Window w,SizeLimits l) noexcept {if(auto s=check();!s)return s;auto* r=find(w);if(!r)return {Error::invalid_window};if((l.max_width&&l.min_width>l.max_width)||(l.max_height&&l.min_height>l.max_height)||std::max({l.min_width,l.min_height,l.max_width,l.max_height})>32767)return {Error::invalid_argument};if(backend_!=Backend::headless){if(auto s=NativeOps::limits(*this,r->native,l);!s)return s;}r->limits=l;return {};}
Status Platform::set_relative_mouse_mode(Window w,bool enabled) noexcept {
    if(auto s=check();!s)return s;auto* r=find(w);if(!r)return {Error::invalid_window};
    if(backend_!=Backend::xcb&&backend_!=Backend::win32)return {Error::unsupported};
    if(r->relative_active==enabled)return {};
    if(enabled&&!config_.raw_mouse)return {Error::unsupported};
    if(auto s=NativeOps::relative(*this,r->native,enabled);!s)return s;
    r->state.input.dx=r->state.input.dy=0;
    // Keep the relative-mode boundary free of stale motion; preserve all other event order.
    auto pending=events_.view();std::size_t n=0;for(auto event:pending)if(event.window!=w||(event.type!=EventType::mouse_move&&event.type!=EventType::raw_mouse))pending[n++]=event;
    while(events_.size()>n)events_.erase(events_.size()-1);
    return {};
}
Result<bool> Platform::relative_mouse_mode(Window w) noexcept {if(auto s=check();!s)return std::unexpected(s);auto* r=find(w);if(!r)return std::unexpected(Status{Error::invalid_window});return r->relative_active;}
Result<GlobalPointer> Platform::global_pointer() noexcept {if(auto s=check();!s)return std::unexpected(s);if(backend_==Backend::headless)return std::unexpected(Status{Error::unsupported});return NativeOps::global_pointer(*this);}
Status Platform::warp_global_pointer(std::int32_t x,std::int32_t y) noexcept {if(auto s=check();!s)return s;if(backend_==Backend::headless)return {Error::unsupported};return NativeOps::warp_global(*this,x,y);}
Status Platform::warp_cursor(Window w,std::int32_t x,std::int32_t y) noexcept {if(auto s=check();!s)return s;auto* r=find(w);if(!r)return {Error::invalid_window};return backend_==Backend::headless?emit({EventType::mouse_move,w,0,x,y}):NativeOps::warp(*this,r->native,x,y);}
}

namespace uwf {Status Platform::taskbar_progress(Window w,ProgressState state,std::uint32_t value) noexcept {if(auto s=check();!s)return s;auto* r=find(w);if(!r)return {Error::invalid_window};if(state>ProgressState::paused||value>1000)return {Error::invalid_argument};return backend_==Backend::headless?Status{}:NativeOps::progress(*this,r->native,state,value);}}

namespace uwf {
Status Platform::displays(DisplayVisitor visitor,void* context) noexcept {if(auto s=check();!s)return s;if(!visitor)return {Error::invalid_argument};if(backend_==Backend::headless)return {Error::unsupported};return NativeOps::displays(*this,visitor,context);}
Status Platform::display_modes(std::uintptr_t id,ModeVisitor visitor,void* context) noexcept {if(auto s=check();!s)return s;if(!visitor||!id)return {Error::invalid_argument};if(backend_==Backend::headless)return {Error::unsupported};return NativeOps::modes(*this,id,visitor,context);}
Result<WindowMetrics> Platform::metrics(Window w) noexcept {if(auto s=check();!s)return std::unexpected(s);auto* r=find(w);if(!r)return std::unexpected(Status{Error::invalid_window});if(backend_==Backend::headless){auto& st=r->state;Rect rect{st.x,st.y,st.width,st.height};return WindowMetrics{rect,rect,1};}return NativeOps::metrics(*this,r->native);}
Status Platform::set_clipboard(std::string_view text) noexcept {if(auto s=check();!s)return s;if(text.find('\0')!=std::string_view::npos)return {Error::invalid_argument};if(backend_==Backend::headless)return {Error::unsupported};return NativeOps::set_clipboard(*this,text);}
Result<std::size_t> Platform::clipboard(std::span<char> dest) noexcept {if(auto s=check();!s)return std::unexpected(s);if(backend_==Backend::headless)return std::unexpected(Status{Error::unsupported});return NativeOps::clipboard(*this,dest);}
}

namespace uwf {Status Platform::request_clipboard() noexcept {if(auto s=check();!s)return s;if(backend_==Backend::headless)return {Error::unsupported};return NativeOps::request_clipboard(*this);}}

namespace uwf {Status Platform::set_text_input_rect(Window w,Rect r) noexcept {if(auto s=check();!s)return s;auto* win=find(w);if(!win)return {Error::invalid_window};if(r.width>INT32_MAX||r.height>INT32_MAX||std::int64_t(r.x)+r.width>INT32_MAX||std::int64_t(r.y)+r.height>INT32_MAX)return {Error::invalid_argument};if(backend_==Backend::headless)return {Error::unsupported};return NativeOps::text_input_rect(*this,win->native,r);}}

namespace uwf {
namespace {
constexpr bool valid_aspect(AspectRatio r) noexcept {return (!r.width&&!r.height)||(r.width&&r.height&&r.width<=32767&&r.height<=32767);}
constexpr bool valid_mime(std::string_view m) noexcept {return !m.empty()&&m.size()<=255&&m.find('/')!=m.npos&&m.find('\0')==m.npos;}
}
Status Platform::aspect_limits(Window w,AspectLimits a) noexcept {
    if(auto s=check();!s)return s;auto* r=find(w);if(!r)return {Error::invalid_window};
    if(!valid_aspect(a.minimum)||!valid_aspect(a.maximum)||(a.minimum.width&&a.maximum.width&&std::uint64_t(a.minimum.width)*a.maximum.height>std::uint64_t(a.maximum.width)*a.minimum.height))return {Error::invalid_argument};
    if(backend_!=Backend::headless){if(auto s=NativeOps::aspect(*this,r->native,a);!s)return s;}r->aspect=a;return {};
}
Result<AspectLimits> Platform::aspect_limits(Window w) noexcept {if(auto s=check();!s)return std::unexpected(s);auto* r=find(w);if(!r)return std::unexpected(Status{Error::invalid_window});return r->aspect;}
Status Platform::set_transient_parent(Window w,Window parent) noexcept {
    if(auto s=check();!s)return s;auto* r=find(w);if(!r)return {Error::invalid_window};auto* owner=parent?find(parent):nullptr;if(parent&&!owner)return {Error::invalid_window};
    for(auto* q=owner;q;q=q->transient_parent?find(q->transient_parent):nullptr)if(q==r)return {Error::invalid_argument};
    if(r->transient_parent==parent)return {};if(r->role!=WindowRole::normal)return fail(Error::unsupported);if(r->modal&&owner)return fail(Error::invalid_argument);if(r->modal&&!owner){if(auto s=set_modal(w,false);!s)return s;}if(backend_!=Backend::headless){if(auto s=NativeOps::transient(*this,r->native,owner?owner->native:0);!s)return s;}r->transient_parent=parent;return {};
}
Status Platform::set_modal(Window w,bool b) noexcept {if(auto s=check();!s)return s;auto* r=find(w);if(!r)return {Error::invalid_window};if(b&&(!r->transient_parent||r->role!=WindowRole::normal))return {Error::invalid_argument};if(backend_==Backend::headless)return {Error::unsupported};if(r->modal==b)return {};auto s=NativeOps::modal(*this,r->native,b);if(s)r->modal=b;return s;}
Status Platform::keyboard_grab(Window w,bool b) noexcept {if(auto s=check();!s)return s;auto* r=find(w);if(!r)return {Error::invalid_window};return backend_==Backend::headless?Status{Error::unsupported}:NativeOps::grab_keyboard(*this,r->native,b);}
Status Platform::inhibit_screensaver(bool b) noexcept {if(auto s=check();!s)return s;return backend_==Backend::headless?Status{Error::unsupported}:NativeOps::screensaver(*this,b);}
Result<Rect> Platform::safe_area(Window w) noexcept {if(auto s=check();!s)return std::unexpected(s);auto* r=find(w);if(!r)return std::unexpected(Status{Error::invalid_window});if(backend_==Backend::cocoa)return NativeOps::safe_area(*this,r->native);if(backend_==Backend::android||backend_==Backend::uikit)return std::unexpected(Status{Error::unsupported});return Rect{0,0,r->state.width,r->state.height};}
Status Platform::set_clipboard_formats(std::span<const ClipboardFormat> formats) noexcept {
    if(auto s=check();!s)return s;
    if(formats.empty())return {Error::invalid_argument};
    for(std::size_t i=0;i<formats.size();++i){if(!valid_mime(formats[i].mime))return {Error::invalid_argument};for(std::size_t j=0;j<i;++j)if(formats[i].mime==formats[j].mime)return {Error::invalid_argument};}
    if(backend_==Backend::headless)return {Error::unsupported};return NativeOps::set_formats(*this,formats);
}
Status Platform::set_clipboard_data(std::string_view m,std::span<const std::byte> d) noexcept {if(auto s=check();!s)return s;if(!valid_mime(m))return {Error::invalid_argument};if(backend_==Backend::headless)return {Error::unsupported};return NativeOps::set_data(*this,m,d);}
Status Platform::request_clipboard_data(std::string_view m) noexcept {if(auto s=check();!s)return s;if(!valid_mime(m))return {Error::invalid_argument};if(backend_==Backend::headless)return {Error::unsupported};return NativeOps::request_data(*this,m);}
Result<std::size_t> Platform::clipboard_data(std::string_view m,std::span<std::byte> d) noexcept {if(auto s=check();!s)return std::unexpected(s);if(!valid_mime(m))return std::unexpected(Status{Error::invalid_argument});if(backend_==Backend::headless)return std::unexpected(Status{Error::unsupported});return NativeOps::get_data(*this,m,d);}
}

namespace uwf {
Status Platform::set_window_shape(Window w,std::optional<ImageView> image,std::uint8_t threshold) noexcept {if(auto s=check();!s)return s;auto* r=find(w);if(!r)return {Error::invalid_window};if(image&&(!image->valid()||!threshold||image->width!=r->state.width||image->height!=r->state.height||r->native_bordered))return {Error::invalid_argument};return backend_==Backend::headless?Status{Error::unsupported}:NativeOps::shape(*this,r->native,image,threshold);}
Status Platform::set_hit_test(Window w,HitTestHandler cb,void* ctx) noexcept {if(auto s=check();!s)return s;auto* r=find(w);if(!r)return {Error::invalid_window};if(backend_!=Backend::win32)return {Error::unsupported};r->hit_test=cb;r->hit_context=ctx;return {};}
}

namespace uwf {Result<std::size_t> Platform::window_icc_profile(Window w,std::span<std::byte> d) noexcept {if(auto s=check();!s)return std::unexpected(s);auto* r=find(w);if(!r)return std::unexpected(Status{Error::invalid_window});if(backend_==Backend::headless)return std::unexpected(Status{Error::unsupported});return NativeOps::icc_profile(*this,r->native,d);}}

namespace uwf {
Status Platform::set_text_input_enabled(Window w,bool enabled) noexcept {
    if(auto s=check();!s)return s;auto* r=find(w);if(!r)return {Error::invalid_window};
    r->high_surrogate=0;r->text_enabled=enabled;return {};
}
Result<bool> Platform::text_input_enabled(Window w) noexcept {if(auto s=check();!s)return std::unexpected(s);auto* r=find(w);if(!r)return std::unexpected(Status{Error::invalid_window});return r->text_enabled;}
Result<Window> Platform::transient_parent(Window w) noexcept {if(auto s=check();!s)return std::unexpected(s);auto* r=find(w);if(!r)return std::unexpected(Status{Error::invalid_window});return r->transient_parent;}
Result<WindowRole> Platform::window_role(Window w) noexcept {if(auto s=check();!s)return std::unexpected(s);auto* r=find(w);if(!r)return std::unexpected(Status{Error::invalid_window});return r->role;}
}

namespace uwf {
Status Platform::request_clipboard_formats() noexcept {if(auto s=check();!s)return s;if(backend_==Backend::headless)return {Error::unsupported};return NativeOps::request_formats(*this);}
Status Platform::clipboard_formats(ClipboardFormatVisitor visitor,void* ctx) noexcept {if(auto s=check();!s)return s;if(!visitor)return {Error::invalid_argument};if(backend_==Backend::headless)return {Error::unsupported};return NativeOps::formats(*this,visitor,ctx);}
}
