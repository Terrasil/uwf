#include <uwf/opengl.hpp>
#include <dlfcn.h>
#include <climits>
#include <memory>
#include <cstdlib>
#include <cstring>
#if defined(UWF_NATIVE_XCB)
#include <X11/Xlib.h>
#undef Status
#include <xcb/xcb.h>
#elif defined(UWF_NATIVE_WAYLAND)
#include <wayland-egl.h>
#elif defined(__ANDROID__)
#include <android/native_window.h>
#endif
namespace uwf::gl {
namespace {
// Minimal private EGL 1.5 ABI. No EGL constants/types in public API.
using EInt=int;using EBool=unsigned;using EEnum=unsigned;using EAttr=std::intptr_t;using EHandle=void*;
constexpr EInt none=0x3038,window_bit=4,red=0x3024,green=0x3023,blue=0x3022,alpha=0x3021,depth=0x3025,stencil=0x3026,samples=0x3031,sample_buffers=0x3032,surface_type=0x3033,renderable=0x3040,visual=0x302e,major=0x3098,minor=0x30fb,profile=0x30fd,debug=0x31b0;
constexpr EEnum gl_api=0x30a2,es_api=0x30a0,platform_x11=0x31d5,platform_wayland=0x31d8,platform_xcb=0x31dc;
struct Api {
    void* lib{};
    EHandle(*get_platform_display)(EEnum,void*,const EAttr*){};
    EHandle(*get_display)(void*){};
    const char*(*query_string)(EHandle,EInt){};
    EHandle(*get_platform_ext)(EEnum,void*,const EInt*){};
    EHandle(*surface_ext)(EHandle,EHandle,void*,const EInt*){};
    EBool(*initialize)(EHandle,EInt*,EInt*){};
    EBool(*terminate)(EHandle){};
    EBool(*bind_api)(EEnum){};
    EEnum(*query_api)(){};
    EBool(*choose)(EHandle,const EInt*,EHandle*,EInt,EInt*){};
    EBool(*attrib)(EHandle,EHandle,EInt,EInt*){};
    EHandle(*context)(EHandle,EHandle,EHandle,const EInt*){};
    EHandle(*platform_surface)(EHandle,EHandle,void*,const EAttr*){};
    #if defined(__ANDROID__)
    EHandle(*legacy_surface)(EHandle,EHandle,ANativeWindow*,const EInt*){};
#else
    EHandle(*legacy_surface)(EHandle,EHandle,std::uintptr_t,const EInt*){};
#endif
    EBool(*destroy_context)(EHandle,EHandle){};
    EBool(*destroy_surface)(EHandle,EHandle){};
    EBool(*current)(EHandle,EHandle,EHandle,EHandle){};
    EHandle(*current_context)(){};
    EBool(*swap)(EHandle,EHandle){};
    EBool(*interval)(EHandle,EInt){};
    EInt(*error)(){};
    Proc(*proc)(const char*){};
    bool load() noexcept {
#if defined(__ANDROID__)
        lib=dlopen("libEGL.so",RTLD_NOW|RTLD_LOCAL);
#else
        lib=dlopen("libEGL.so.1",RTLD_NOW|RTLD_LOCAL);
        if(!lib)lib=dlopen("libEGL.so",RTLD_NOW|RTLD_LOCAL);
#endif
        if(!lib)return false;
#define LOAD(member,name) member=reinterpret_cast<decltype(member)>(dlsym(lib,name));if(!member)return false
        LOAD(get_display,"eglGetDisplay");LOAD(query_string,"eglQueryString");LOAD(initialize,"eglInitialize");LOAD(terminate,"eglTerminate");LOAD(bind_api,"eglBindAPI");LOAD(query_api,"eglQueryAPI");LOAD(choose,"eglChooseConfig");LOAD(attrib,"eglGetConfigAttrib");LOAD(context,"eglCreateContext");LOAD(legacy_surface,"eglCreateWindowSurface");LOAD(destroy_context,"eglDestroyContext");LOAD(destroy_surface,"eglDestroySurface");LOAD(current,"eglMakeCurrent");LOAD(current_context,"eglGetCurrentContext");LOAD(swap,"eglSwapBuffers");LOAD(interval,"eglSwapInterval");LOAD(error,"eglGetError");LOAD(proc,"eglGetProcAddress");
#undef LOAD
        get_platform_display=reinterpret_cast<decltype(get_platform_display)>(dlsym(lib,"eglGetPlatformDisplay"));
        platform_surface=reinterpret_cast<decltype(platform_surface)>(dlsym(lib,"eglCreatePlatformWindowSurface"));
        get_platform_ext=reinterpret_cast<decltype(get_platform_ext)>(proc("eglGetPlatformDisplayEXT"));surface_ext=reinterpret_cast<decltype(surface_ext)>(proc("eglCreatePlatformWindowSurfaceEXT"));return true;
    }
    ~Api(){if(lib)dlclose(lib);}
};
// Cold-path ownership only. EGL initialization is not reference-counted by EGL.
struct Shared {EHandle display{};unsigned refs{};Shared* next{};};
std::mutex display_mutex;Shared* displays{};
Status acquire(Api& a,EHandle d) noexcept {std::lock_guard lock(display_mutex);for(auto* p=displays;p;p=p->next)if(p->display==d){++p->refs;return {};}
    auto* p=new(std::nothrow) Shared{d,1,displays};if(!p)return {Error::out_of_memory};EInt maj{},min{};if(!a.initialize(d,&maj,&min)){auto e=a.error();delete p;return {Error::native_failure,e};}if(maj<1||(maj==1&&min<5)){a.terminate(d);delete p;return {Error::unsupported};}displays=p;return {};}
void release(Api& a,EHandle d) noexcept {std::lock_guard lock(display_mutex);auto** p=&displays;while(*p&&(*p)->display!=d)p=&(*p)->next;if(!*p)return;auto* v=*p;if(--v->refs==0){a.terminate(d);*p=v->next;delete v;}}
struct Impl {Api api;EHandle display{},surface{},context{};bool acquired{};EEnum client_api{};
#if defined(UWF_NATIVE_XCB)
    Display* xdisplay{};bool xcb_platform{};
#elif defined(UWF_NATIVE_WAYLAND)
    wl_egl_window* wlwindow{};
#elif defined(__ANDROID__)
    ANativeWindow* android_window{};
#endif
    ~Impl(){if(context)api.destroy_context(display,context);if(surface)api.destroy_surface(display,surface);if(acquired)release(api,display);
#if defined(UWF_NATIVE_XCB)
    if(xdisplay)XCloseDisplay(xdisplay);
#elif defined(UWF_NATIVE_WAYLAND)
    if(wlwindow)wl_egl_window_destroy(wlwindow);
#elif defined(__ANDROID__)
    if(android_window)ANativeWindow_release(android_window);
#endif
    }
};
Status err(Impl& i) noexcept{return {Error::native_failure,i.api.error()};}
}
Status Context::create(NativeHandle h,Config c) noexcept {
    if(valid())return {Error::already_initialized};if(!h.window||!detail::valid(c))return {Error::invalid_argument};
#if defined(UWF_NATIVE_XCB)
    if(h.backend!=Backend::xcb||!h.connection)return {Error::unsupported};
#elif defined(UWF_NATIVE_WAYLAND)
    if(h.backend!=Backend::wayland||!h.connection)return {Error::unsupported};
#elif defined(__ANDROID__)
    if(h.backend!=Backend::android||c.profile!=Profile::es)return {Error::unsupported};
#else
    return {Error::unsupported};
#endif
    auto* i=new(std::nothrow) Impl;if(!i)return {Error::out_of_memory};auto fail=[&](uwf::Status s){delete i;return s;};auto& a=i->api;if(!a.load())return fail({Error::unsupported});EInt required_visual=-1;
#if defined(UWF_NATIVE_XCB)
    if(!a.get_platform_display||!a.platform_surface)return fail({Error::unsupported});
    auto* connection=static_cast<xcb_connection_t*>(h.connection);auto* attrs=xcb_get_window_attributes_reply(connection,xcb_get_window_attributes(connection,static_cast<xcb_window_t>(h.window)),nullptr);if(!attrs)return fail({Error::native_failure});required_visual=static_cast<EInt>(attrs->visual);std::free(attrs);
    // Prefer the existing XCB connection. Drivers without the XCB extension use Xlib.
    const char* extensions=a.query_string(nullptr,0x3055);
    if(extensions&&std::strstr(extensions,"EGL_EXT_platform_xcb ")&&a.get_platform_ext&&a.surface_ext){i->display=a.get_platform_ext(platform_xcb,h.connection,nullptr);i->xcb_platform=i->display!=nullptr;}
    if(!i->display){i->xdisplay=XOpenDisplay(nullptr);if(!i->xdisplay)return fail({Error::native_failure});i->display=a.get_platform_display(platform_x11,i->xdisplay,nullptr);}
#elif defined(UWF_NATIVE_WAYLAND)
    if(!a.get_platform_display||!a.platform_surface)return fail({Error::unsupported});i->display=a.get_platform_display(platform_wayland,h.connection,nullptr);
#elif defined(__ANDROID__)
    i->android_window=reinterpret_cast<ANativeWindow*>(h.window);ANativeWindow_acquire(i->android_window);i->display=a.get_display(nullptr);
#endif
    if(!i->display)return fail(err(*i));if(auto s=acquire(a,i->display);!s)return fail(s);i->acquired=true;
    const bool es=c.profile==Profile::es;i->client_api=es?es_api:gl_api;const auto previous_api=a.query_api();if(!a.bind_api(i->client_api))return fail(err(*i));
    auto failure=[&](uwf::Status s){a.bind_api(previous_api);return fail(s);};
    const EInt attrs_list[]={surface_type,window_bit,renderable,es?(c.major>=3?0x40:c.major==2?4:1):8,red,c.red,green,c.green,blue,c.blue,alpha,c.alpha,depth,c.depth,stencil,c.stencil,sample_buffers,c.samples?1:0,samples,c.samples,none};
    EInt count=0;if(!a.choose(i->display,attrs_list,nullptr,0,&count))return failure(err(*i));if(count<=0)return failure({Error::unsupported});
    EHandle local[32];std::unique_ptr<EHandle[]> extra;EHandle* configs=local;if(count>32){extra.reset(new(std::nothrow) EHandle[count]);if(!extra)return failure({Error::out_of_memory});configs=extra.get();}
    if(!a.choose(i->display,attrs_list,configs,count,&count))return failure(err(*i));EHandle chosen=nullptr;
    for(int k=0;k<count;++k){EInt v=0;if(required_visual>=0&&(!a.attrib(i->display,configs[k],visual,&v)||v!=required_visual))continue;chosen=configs[k];break;}
    if(!chosen)return failure({Error::unsupported});
    EInt ca[13]={major,int(c.major),minor,int(c.minor),debug,c.debug?1:0,none};if(!es&&(c.major>3||(c.major==3&&c.minor>=2))){ca[6]=profile;ca[7]=c.profile==Profile::core?1:2;ca[8]=none;}else if(!es&&c.profile==Profile::core)return failure({Error::unsupported});
    i->context=a.context(i->display,chosen,nullptr,ca);if(!i->context)return failure(err(*i));
#if defined(UWF_NATIVE_XCB)
    if(i->xcb_platform){xcb_window_t xid=static_cast<xcb_window_t>(h.window);i->surface=a.surface_ext(i->display,chosen,&xid,nullptr);}else{::Window xid=static_cast<::Window>(h.window);i->surface=a.platform_surface(i->display,chosen,&xid,nullptr);}
#elif defined(UWF_NATIVE_WAYLAND)
    i->wlwindow=wl_egl_window_create(reinterpret_cast<wl_surface*>(h.window),1,1);if(!i->wlwindow)return failure({Error::out_of_memory});i->surface=a.platform_surface(i->display,chosen,i->wlwindow,nullptr);
#elif defined(__ANDROID__)
    EInt format=0;if(!a.attrib(i->display,chosen,visual,&format))return failure(err(*i));if(ANativeWindow_setBuffersGeometry(i->android_window,0,0,format)!=0)return failure({Error::native_failure});i->surface=a.legacy_surface(i->display,chosen,i->android_window,nullptr);
#endif
    if(!i->surface)return failure(err(*i));if(!a.current(i->display,i->surface,i->surface,i->context))return failure(err(*i));impl_=i;return {};
}
Status Context::destroy() noexcept {if(!valid())return {Error::not_initialized};auto* i=static_cast<Impl*>(impl_);if(i->api.current_context()==i->context&&!i->api.current(i->display,nullptr,nullptr,nullptr))return err(*i);if(!i->api.destroy_context(i->display,i->context))return err(*i);i->context=nullptr;delete i;impl_=nullptr;return {};}
Status Context::make_current() noexcept {if(!valid())return {Error::not_initialized};auto* i=static_cast<Impl*>(impl_);return i->api.bind_api(i->client_api)&&i->api.current(i->display,i->surface,i->surface,i->context)?Status{}:err(*i);}
Status Context::release_current() noexcept {if(!valid())return {Error::not_initialized};auto* i=static_cast<Impl*>(impl_);if(i->api.current_context()!=i->context)return {Error::wrong_thread};return i->api.current(i->display,nullptr,nullptr,nullptr)?Status{}:err(*i);}
Status Context::swap() noexcept {if(!valid())return {Error::not_initialized};auto* i=static_cast<Impl*>(impl_);return i->api.swap(i->display,i->surface)?Status{}:err(*i);}
Status Context::swap_interval(int n) noexcept {if(!valid())return {Error::not_initialized};auto* i=static_cast<Impl*>(impl_);if(i->api.current_context()!=i->context)return {Error::wrong_thread};return i->api.interval(i->display,n)?Status{}:err(*i);}
Status Context::resize(std::uint32_t w,std::uint32_t h) noexcept {if(!valid())return {Error::not_initialized};if(!w||!h||w>INT_MAX||h>INT_MAX)return {Error::invalid_argument};
#if defined(UWF_NATIVE_WAYLAND)
    wl_egl_window_resize(static_cast<Impl*>(impl_)->wlwindow,int(w),int(h),0,0);
#endif
    return {};
}
Proc Context::proc(const char* n) const noexcept {if(!valid()||!n||!*n)return nullptr;auto& a=static_cast<Impl*>(impl_)->api;return a.proc(n);}
}
