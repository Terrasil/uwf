#include "native.hpp"
#if defined(TPL_NATIVE_ANDROID)
#include <android/native_window.h>
#elif defined(TPL_NATIVE_UIKIT)
extern "C" void tpl_retain_layer(void*) noexcept;
extern "C" void tpl_release_layer(void*) noexcept;
extern "C" bool tpl_ui_main_thread() noexcept;
#endif
namespace tpl::detail {
namespace {
void retain(void* h) noexcept {
#if defined(TPL_NATIVE_ANDROID)
 ANativeWindow_acquire(static_cast<ANativeWindow*>(h));
#else
 tpl_retain_layer(h);
#endif
}
void release(void* h) noexcept {
 if(!h)return;
#if defined(TPL_NATIVE_ANDROID)
 ANativeWindow_release(static_cast<ANativeWindow*>(h));
#else
 tpl_release_layer(h);
#endif
}
}
Status NativeOps::init(Platform& p) noexcept {
#if defined(TPL_NATIVE_UIKIT)
 if(!tpl_ui_main_thread())return {Error::wrong_thread};
#endif
 if(config(p).raw_mouse)return {Error::unsupported};return {};
}
void NativeOps::shutdown(Platform&) noexcept{}
Result<std::uintptr_t> NativeOps::create(Platform& p,Window,const WindowDesc&) noexcept {
 // A logical window, not a native surface. Host attaches after lifecycle callback.
 if(p.windows_.size()>1)return std::unexpected(Status{Error::unsupported});
 return std::uintptr_t{0};
}
Status NativeOps::destroy(Platform&,std::uintptr_t h) noexcept {release(reinterpret_cast<void*>(h));return {};}
Status NativeOps::resize(Platform&,std::uintptr_t,std::uint32_t,std::uint32_t) noexcept{return {Error::unsupported};}
Status NativeOps::show(Platform&,std::uintptr_t,bool) noexcept{return {Error::unsupported};}
Status NativeOps::title(Platform&,std::uintptr_t,std::string_view) noexcept{return {Error::unsupported};}
Status NativeOps::poll(Platform&) noexcept{return {};}
void* NativeOps::connection(Platform&) noexcept{return nullptr;}
Status NativeOps::attach(Platform& p,Window w,MobileSurface s) noexcept {
 if(handle(p,w))return {Error::invalid_argument}; // require explicit detach before replacing
 retain(s.handle);bind(p,w,reinterpret_cast<std::uintptr_t>(s.handle));
 event(p,{EventType::surface_available,w});event(p,{EventType::resized,w,0,static_cast<int>(s.width),static_cast<int>(s.height)});event(p,{EventType::pixel_resized,w,0,static_cast<int>(s.width),static_cast<int>(s.height)});return {};
}
Status NativeOps::detach(Platform& p,Window w) noexcept {auto h=handle(p,w);if(!h)return {Error::invalid_argument};bind(p,w,0);release(reinterpret_cast<void*>(h));event(p,{EventType::surface_lost,w});return {};}
}
