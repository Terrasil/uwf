#include <tpl/opengl.hpp>
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <GL/gl.h>
namespace tpl::gl {
namespace {
using CreateAttrib=HGLRC(WINAPI*)(HDC,HGLRC,const int*);
using Interval=BOOL(WINAPI*)(int);
struct Impl {HWND window{};HDC dc{};HGLRC rc{};Interval interval{};};
Status last() noexcept{return {Error::native_failure,GetLastError()};}
Proc lookup(const char* n) noexcept {
    auto f=wglGetProcAddress(n);auto v=reinterpret_cast<std::uintptr_t>(f);
    if(v>3&&v!=~std::uintptr_t{})return reinterpret_cast<Proc>(f);
    return reinterpret_cast<Proc>(GetProcAddress(GetModuleHandleW(L"opengl32.dll"),n));
}
void cleanup(Impl* i) noexcept {if(i->rc)wglDeleteContext(i->rc);if(i->dc)ReleaseDC(i->window,i->dc);delete i;}
}
Status Context::create(NativeHandle h,Config c) noexcept {
    if(valid())return {Error::already_initialized};if(h.backend!=Backend::win32)return {Error::unsupported};
    if(!h.window||!detail::valid(c))return {Error::invalid_argument};if(c.profile==Profile::es||c.samples)return {Error::unsupported};
    auto* i=new(std::nothrow) Impl;if(!i)return {Error::out_of_memory};i->window=reinterpret_cast<HWND>(h.window);
    if(!(GetClassLongPtrW(i->window,GCL_STYLE)&CS_OWNDC)){delete i;return {Error::invalid_argument};}
    i->dc=GetDC(i->window);if(!i->dc){auto s=last();cleanup(i);return s;}
    PIXELFORMATDESCRIPTOR p{};p.nSize=sizeof(p);p.nVersion=1;p.dwFlags=PFD_DRAW_TO_WINDOW|PFD_SUPPORT_OPENGL|PFD_DOUBLEBUFFER;p.iPixelType=PFD_TYPE_RGBA;p.cColorBits=c.red+c.green+c.blue+c.alpha;p.cRedBits=c.red;p.cGreenBits=c.green;p.cBlueBits=c.blue;p.cAlphaBits=c.alpha;p.cDepthBits=c.depth;p.cStencilBits=c.stencil;p.iLayerType=PFD_MAIN_PLANE;
    int pf=GetPixelFormat(i->dc);if(!pf){pf=ChoosePixelFormat(i->dc,&p);if(!pf||!SetPixelFormat(i->dc,pf,&p)){auto s=last();cleanup(i);return s;}}
    PIXELFORMATDESCRIPTOR actual{};if(!DescribePixelFormat(i->dc,pf,sizeof(actual),&actual)||(actual.dwFlags&p.dwFlags)!=p.dwFlags||actual.cRedBits<c.red||actual.cGreenBits<c.green||actual.cBlueBits<c.blue||actual.cAlphaBits<c.alpha||actual.cDepthBits<c.depth||actual.cStencilBits<c.stencil){cleanup(i);return {Error::unsupported};}
    auto old_rc=wglGetCurrentContext();auto old_dc=wglGetCurrentDC();auto restore=[&]{wglMakeCurrent(old_dc,old_rc);};
    i->rc=wglCreateContext(i->dc);if(!i->rc||!wglMakeCurrent(i->dc,i->rc)){auto s=last();restore();cleanup(i);return s;}
    if(c.major>=3||c.debug){
        auto create=reinterpret_cast<CreateAttrib>(lookup("wglCreateContextAttribsARB"));if(!create){restore();cleanup(i);return {Error::unsupported};}
        int a[11]={0x2091,int(c.major),0x2092,int(c.minor),0x2094,c.debug?1:0,0};if(c.major>3||(c.major==3&&c.minor>=2)){a[6]=0x9126;a[7]=c.profile==Profile::core?1:2;a[8]=0;}
        auto modern=create(i->dc,nullptr,a);if(!modern){auto s=last();restore();cleanup(i);return s;}
        if(!wglMakeCurrent(i->dc,modern)){auto s=last();wglDeleteContext(modern);restore();cleanup(i);return s;}wglDeleteContext(i->rc);i->rc=modern;
    }else if(c.profile==Profile::core){restore();cleanup(i);return {Error::unsupported};}
    i->interval=reinterpret_cast<Interval>(lookup("wglSwapIntervalEXT"));impl_=i;return {};
}
Status Context::destroy() noexcept {if(!valid())return {Error::not_initialized};auto* i=static_cast<Impl*>(impl_);if(wglGetCurrentContext()==i->rc&&!wglMakeCurrent(nullptr,nullptr))return last();if(!wglDeleteContext(i->rc))return last();i->rc=nullptr;cleanup(i);impl_=nullptr;return {};}
Status Context::make_current() noexcept {if(!valid())return {Error::not_initialized};auto* i=static_cast<Impl*>(impl_);return wglMakeCurrent(i->dc,i->rc)?Status{}:last();}
Status Context::release_current() noexcept {if(!valid())return {Error::not_initialized};auto* i=static_cast<Impl*>(impl_);if(wglGetCurrentContext()!=i->rc)return {Error::wrong_thread};return wglMakeCurrent(nullptr,nullptr)?Status{}:last();}
Status Context::swap() noexcept {if(!valid())return {Error::not_initialized};return SwapBuffers(static_cast<Impl*>(impl_)->dc)?Status{}:last();}
Status Context::swap_interval(int n) noexcept {if(!valid())return {Error::not_initialized};auto* i=static_cast<Impl*>(impl_);if(!i->interval)return {Error::unsupported};if(wglGetCurrentContext()!=i->rc)return {Error::wrong_thread};return i->interval(n)?Status{}:last();}
Status Context::resize(std::uint32_t w,std::uint32_t h) noexcept {if(!valid())return {Error::not_initialized};return w&&h?Status{}:Status{Error::invalid_argument};}
Proc Context::proc(const char* n) const noexcept {return valid()&&n&&*n?lookup(n):nullptr;}
}
