#include <tpl/opengl.hpp>
#import <AppKit/AppKit.h>
#import <OpenGL/gl.h>
#include <dlfcn.h>
namespace tpl::gl {
Status Context::create(NativeHandle h,Config c) noexcept {@autoreleasepool{
    if(valid())return {Error::already_initialized};if(h.backend!=Backend::cocoa)return {Error::unsupported};if(!h.native_window||!detail::valid(c))return {Error::invalid_argument};if(![NSThread isMainThread])return {Error::wrong_thread};
    if(c.profile==Profile::es||c.debug||c.major>4||(c.major==4&&c.minor>1))return {Error::unsupported};
    auto* w=reinterpret_cast<NSWindow*>(h.native_window);if(h.window)return {Error::invalid_argument};
    NSOpenGLPixelFormatAttribute a[32];unsigned n=0;auto add=[&](NSOpenGLPixelFormatAttribute k,unsigned v){a[n++]=k;a[n++]=v;};a[n++]=NSOpenGLPFAAccelerated;a[n++]=NSOpenGLPFADoubleBuffer;
    if(c.profile==Profile::core){if(c.major<3||(c.major==3&&c.minor<2))return {Error::unsupported};add(NSOpenGLPFAOpenGLProfile,c.major>=4||c.minor>=3?NSOpenGLProfileVersion4_1Core:NSOpenGLProfileVersion3_2Core);}else{if(c.major>2||(c.major==2&&c.minor>1))return {Error::unsupported};add(NSOpenGLPFAOpenGLProfile,NSOpenGLProfileVersionLegacy);}
    add(NSOpenGLPFAColorSize,c.red+c.green+c.blue);add(NSOpenGLPFAAlphaSize,c.alpha);add(NSOpenGLPFADepthSize,c.depth);add(NSOpenGLPFAStencilSize,c.stencil);if(c.samples){add(NSOpenGLPFASampleBuffers,1);add(NSOpenGLPFASamples,c.samples);}a[n]=0;
    NSOpenGLPixelFormat* pf=[[NSOpenGLPixelFormat alloc] initWithAttributes:a];if(!pf)return {Error::unsupported};auto* ctx=[[NSOpenGLContext alloc] initWithFormat:pf shareContext:nil];[pf release];if(!ctx)return {Error::native_failure};[w.contentView setWantsBestResolutionOpenGLSurface:YES];[ctx setView:w.contentView];[ctx makeCurrentContext];impl_=ctx;return {};
}}
Status Context::destroy() noexcept {if(!valid())return {Error::not_initialized};if(![NSThread isMainThread])return {Error::wrong_thread};auto* c=reinterpret_cast<NSOpenGLContext*>(impl_);if([NSOpenGLContext currentContext]==c)[NSOpenGLContext clearCurrentContext];[c clearDrawable];[c release];impl_=nullptr;return {};}
Status Context::make_current() noexcept {if(!valid())return {Error::not_initialized};[reinterpret_cast<NSOpenGLContext*>(impl_) makeCurrentContext];return {};}
Status Context::release_current() noexcept {if(!valid())return {Error::not_initialized};if([NSOpenGLContext currentContext]!=reinterpret_cast<NSOpenGLContext*>(impl_))return {Error::wrong_thread};[NSOpenGLContext clearCurrentContext];return {};}
Status Context::swap() noexcept {if(!valid())return {Error::not_initialized};[reinterpret_cast<NSOpenGLContext*>(impl_) flushBuffer];return {};}
Status Context::swap_interval(int interval) noexcept {if(!valid())return {Error::not_initialized};if(interval<0||interval>1)return {Error::unsupported};GLint n=interval;[reinterpret_cast<NSOpenGLContext*>(impl_) setValues:&n forParameter:NSOpenGLContextParameterSwapInterval];return {};}
Status Context::resize(std::uint32_t w,std::uint32_t h) noexcept {if(!valid())return {Error::not_initialized};if(!w||!h)return {Error::invalid_argument};[reinterpret_cast<NSOpenGLContext*>(impl_) update];return {};}
Proc Context::proc(const char* name) const noexcept {return valid()&&name&&*name?reinterpret_cast<Proc>(dlsym(RTLD_DEFAULT,name)):nullptr;}
}
