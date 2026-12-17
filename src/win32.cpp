#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <imm.h>
#include <memory>
#include <dwmapi.h>
#include <shobjidl.h>
#include <shellapi.h>
#include <cwchar>
#include <cstring>
#include "native.hpp"
#include "shape_runs.hpp"
#include <uwf/pixels.hpp>
namespace uwf::detail {
namespace {
constexpr wchar_t cls[]=L"uwf.Window.v01";
#if UWF_OPENGL
constexpr wchar_t gl_cls[]=L"uwf.GLWindow.v01";
#endif
struct CreateArgs {Platform* p;Window id;};
struct Win {HINSTANCE instance{}; bool registered{},gl_registered{},screensaver_inhibited{};};
Win& win(Platform& p){return *static_cast<Win*>(NativeOps::data(p));}
Status last(){return {Error::native_failure,GetLastError()};}
// Keep the native sizing frame, even when user resize is disabled. No custom painting.
constexpr LONG_PTR window_style(bool bordered,bool resizable,bool maximizable,bool minimizable) noexcept {
    if(!bordered)return WS_POPUP;
    LONG_PTR style=WS_OVERLAPPEDWINDOW;
    if(!resizable||!maximizable)style&=~static_cast<LONG_PTR>(WS_MAXIMIZEBOX);
    if(!minimizable)style&=~static_cast<LONG_PTR>(WS_MINIMIZEBOX);
    return style;
}
Status dwm_status(HRESULT hr) noexcept {
    if(SUCCEEDED(hr))return {};
    return {hr==E_INVALIDARG||hr==E_NOTIMPL||hr==HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED)||hr==HRESULT_FROM_WIN32(ERROR_CALL_NOT_IMPLEMENTED)?Error::unsupported:Error::native_failure,hr};
}
bool system_dark() noexcept {
    DWORD light=1,size=sizeof(light);
    return RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",L"AppsUseLightTheme",RRF_RT_REG_DWORD,nullptr,&light,&size)==ERROR_SUCCESS&&light==0;
}
Status apply_theme(HWND h,Theme theme) noexcept {
    HIGHCONTRASTW hc{sizeof(hc)};
    const bool high=SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof(hc),&hc,0)&&(hc.dwFlags&HCF_HIGHCONTRASTON);
    BOOL dark=!high&&(theme==Theme::dark||(theme==Theme::system&&system_dark()));
    // Numeric attributes allow older MinGW headers. 19 is an undocumented legacy Win10 fallback.
    HRESULT hr=DwmSetWindowAttribute(h,20,&dark,sizeof(dark));
    if(hr==E_INVALIDARG)hr=DwmSetWindowAttribute(h,19,&dark,sizeof(dark));
    return dwm_status(hr);
}
void size_menu(HWND h,bool enabled) noexcept {
    if(auto menu=GetSystemMenu(h,FALSE))EnableMenuItem(menu,SC_SIZE,MF_BYCOMMAND|(enabled&&!IsIconic(h)&&!IsZoomed(h)?MF_ENABLED:MF_GRAYED));
}

Status set_style(HWND h,LONG_PTR style) noexcept {
    SetLastError(0);
    if(!SetWindowLongPtrW(h,GWL_STYLE,style)&&GetLastError())return last();
    return {};
}
BOOL adjust_frame(HWND h,RECT& r,DWORD style,DWORD ex) noexcept {
    // Use the DPI of this window when available, including older Win10 builds.
    auto module=GetModuleHandleW(L"user32.dll");
    using Dpi=UINT(WINAPI*)(HWND);
    using Adjust=BOOL(WINAPI*)(LPRECT,DWORD,BOOL,DWORD,UINT);
    auto dpi=reinterpret_cast<Dpi>(GetProcAddress(module,"GetDpiForWindow"));
    auto adjust=reinterpret_cast<Adjust>(GetProcAddress(module,"AdjustWindowRectExForDpi"));
    if(dpi&&adjust)if(auto value=dpi(h))return adjust(&r,style,FALSE,ex,value);
    return AdjustWindowRectEx(&r,style,FALSE,ex);
}
Status change_frame(HWND h,LONG_PTR old_style,LONG_PTR new_style,bool preserve_client) noexcept {
    if(old_style==new_style)return {};
    RECT client{};POINT origin{};
    // Minimized/maximized windows are controlled by the window manager.
    const bool preserve=preserve_client&&!IsIconic(h)&&!IsZoomed(h);
    if(preserve&&(!GetClientRect(h,&client)||!ClientToScreen(h,&origin)))return last();
    constexpr UINT flags=SWP_NOZORDER|SWP_NOACTIVATE|SWP_FRAMECHANGED;
    RECT adjusted=client;
    if(preserve&&!adjust_frame(h,adjusted,static_cast<DWORD>(new_style),static_cast<DWORD>(GetWindowLongPtrW(h,GWL_EXSTYLE))))return last();
    if(auto status=set_style(h,new_style);!status)return status;
    const BOOL ok=preserve?SetWindowPos(h,nullptr,origin.x+adjusted.left,origin.y+adjusted.top,
        adjusted.right-adjusted.left,adjusted.bottom-adjusted.top,flags):
        SetWindowPos(h,nullptr,0,0,0,0,flags|SWP_NOMOVE|SWP_NOSIZE);
    if(!ok){auto status=last();(void)set_style(h,old_style);SetWindowPos(h,nullptr,0,0,0,0,flags|SWP_NOMOVE|SWP_NOSIZE);return status;}
    return {};
}

struct Wide {wchar_t stack[256]{};wchar_t* p=stack;~Wide(){if(p!=stack)delete[] p;} Status convert(std::string_view v){if(v.empty()){p[0]=0;return {};}if(v.size()>INT_MAX)return {Error::invalid_argument};int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,v.data(),static_cast<int>(v.size()),nullptr,0);if(!n)return last();if(n>=256){p=new(std::nothrow) wchar_t[static_cast<std::size_t>(n)+1];if(!p){p=stack;return {Error::out_of_memory};}}if(!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,v.data(),static_cast<int>(v.size()),p,n))return last();p[n]=0;return {};}};
// Preserve the native packet for clients; raw input is opt-in. The core only
// accumulates relative motion, not a second copy of the ordinary button/key state.
void deliver_raw(Platform& p,Window id,const RAWINPUT& raw) noexcept {
    const auto& cfg=NativeOps::config(p);
    if(raw.header.dwType==RIM_TYPEMOUSE&&cfg.raw_mouse){const auto& mouse=raw.data.mouse;const bool absolute=(mouse.usFlags&MOUSE_MOVE_ABSOLUTE)!=0;
        if(cfg.raw_handler){RawSample sample{};sample.kind=RawKind::mouse;sample.device=reinterpret_cast<std::uintptr_t>(raw.header.hDevice);sample.x=mouse.lLastX;sample.y=mouse.lLastY;sample.flags=mouse.usButtonFlags;sample.absolute=absolute;sample.code=mouse.usFlags;if(mouse.usButtonFlags&(RI_MOUSE_WHEEL|RI_MOUSE_HWHEEL))sample.wheel=static_cast<SHORT>(mouse.usButtonData);cfg.raw_handler(cfg.raw_context,id,sample);}
        if(!absolute&&(mouse.lLastX||mouse.lLastY))NativeOps::event(p,{EventType::raw_mouse,id,0,mouse.lLastX,mouse.lLastY,0,static_cast<std::int64_t>(reinterpret_cast<std::uintptr_t>(raw.header.hDevice))});
    }else if(raw.header.dwType==RIM_TYPEKEYBOARD&&cfg.raw_keyboard&&cfg.raw_handler){const auto& key=raw.data.keyboard;RawSample sample{};sample.kind=RawKind::keyboard;sample.control=RawControl::key;sample.native_code=key.MakeCode|((key.Flags&RI_KEY_E0)?0x100u:0u);sample.device=reinterpret_cast<std::uintptr_t>(raw.header.hDevice);sample.flags=key.Flags;sample.code=static_cast<unsigned>(key_from_win32(sample.native_code));sample.released=(key.Flags&RI_KEY_BREAK)!=0;cfg.raw_handler(cfg.raw_context,id,sample);}
}
void drain_raw_batch(Platform& p,Window id) noexcept {
    // Native 64-bit layout. WOW64 uses a different header layout; the ordinary
    // GetRawInputData path remains available there. Only run when explicitly
    // requested, for one live window on this GUI thread.
    if constexpr(sizeof(void*)==8){
        alignas(RAWINPUT) std::byte bytes[8192];
        // Bound each drain so continuous 8 kHz input cannot monopolize the GUI.
        for(unsigned iteration=0;iteration<4;++iteration){UINT size=sizeof(bytes);UINT count=GetRawInputBuffer(reinterpret_cast<PRAWINPUT>(bytes),&size,sizeof(RAWINPUTHEADER));if(!count||count==UINT(-1))return;
            std::size_t offset=0;for(UINT i=0;i<count;++i){if(offset>sizeof(bytes)-sizeof(RAWINPUTHEADER))return;RAWINPUT packet{};std::memcpy(&packet.header,bytes+offset,sizeof(RAWINPUTHEADER));auto n=static_cast<std::size_t>(packet.header.dwSize);if(n<sizeof(RAWINPUTHEADER)||n>sizeof(bytes)-offset)return;
                if(packet.header.dwType==RIM_TYPEMOUSE&&n>=offsetof(RAWINPUT,data)+sizeof(RAWMOUSE)){std::memcpy(&packet.data.mouse,bytes+offset+offsetof(RAWINPUT,data),sizeof(RAWMOUSE));deliver_raw(p,id,packet);}
                else if(packet.header.dwType==RIM_TYPEKEYBOARD&&n>=offsetof(RAWINPUT,data)+sizeof(RAWKEYBOARD)){std::memcpy(&packet.data.keyboard,bytes+offset+offsetof(RAWINPUT,data),sizeof(RAWKEYBOARD));deliver_raw(p,id,packet);}
                offset+=(n+7)&~std::size_t(7);}
        }
    }
}
LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){auto* p=reinterpret_cast<Platform*>(GetWindowLongPtrW(h,GWLP_USERDATA));if(m==WM_NCCREATE){auto* c=reinterpret_cast<CREATESTRUCTW*>(l);auto* args=static_cast<CreateArgs*>(c->lpCreateParams);p=args->p;NativeOps::bind(*p,args->id,reinterpret_cast<std::uintptr_t>(h));SetWindowLongPtrW(h,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(p));}if(!p)return DefWindowProcW(h,m,w,l);auto id=NativeOps::lookup(*p,reinterpret_cast<std::uintptr_t>(h));if(!id)return DefWindowProcW(h,m,w,l);Event e{};e.window=id;switch(m){
case WM_SETTINGCHANGE: {
    // Appearance changes are event-driven, never polled. Honor high contrast for all modes.
    if(auto* r=NativeOps::record(*p,reinterpret_cast<std::uintptr_t>(h))) (void)apply_theme(h,r->theme);
    return DefWindowProcW(h,m,w,l);
}
case WM_NCHITTEST:{
    if(auto* r=NativeOps::record(*p,reinterpret_cast<std::uintptr_t>(h));r&&r->role==WindowRole::tooltip)return HTTRANSPARENT;
    const auto hit=DefWindowProcW(h,m,w,l);
    if(auto* r=NativeOps::record(*p,reinterpret_cast<std::uintptr_t>(h))){
        if(hit==HTCLIENT&&r->hit_test){POINT pt{GET_X_LPARAM(l),GET_Y_LPARAM(l)};if(ScreenToClient(h,&pt)){const bool can_resize=r->native_resizable;auto mode=r->hit_test(r->hit_context,id,pt.x,pt.y);if(mode==HitTest::draggable)return HTCAPTION;if(can_resize){switch(mode){case HitTest::resize_top_left:return HTTOPLEFT;case HitTest::resize_top:return HTTOP;case HitTest::resize_top_right:return HTTOPRIGHT;case HitTest::resize_right:return HTRIGHT;case HitTest::resize_bottom_right:return HTBOTTOMRIGHT;case HitTest::resize_bottom:return HTBOTTOM;case HitTest::resize_bottom_left:return HTBOTTOMLEFT;case HitTest::resize_left:return HTLEFT;default:break;}}}}
        if((hit==HTGROWBOX||(hit>=HTLEFT&&hit<=HTBOTTOMRIGHT))&&!r->native_resizable)return HTBORDER;
    }
    return hit;
}
case WM_SYSCOMMAND:{
    const auto command=w&0xfff0;
    if(command==SC_SIZE||command==SC_MAXIMIZE||command==SC_MINIMIZE){
        if(auto* r=NativeOps::record(*p,reinterpret_cast<std::uintptr_t>(h));r&&
          ((command==SC_SIZE&&!r->native_resizable)||(command==SC_MAXIMIZE&&(!r->native_resizable||!r->native_maximizable))||(command==SC_MINIMIZE&&!r->native_minimizable)))return 0;
    }
    return DefWindowProcW(h,m,w,l);
}
case WM_INITMENUPOPUP:{
    const auto result=DefWindowProcW(h,m,w,l);
    if(HIWORD(l))if(auto* r=NativeOps::record(*p,reinterpret_cast<std::uintptr_t>(h))){
        auto menu=reinterpret_cast<HMENU>(w);
        EnableMenuItem(menu,SC_SIZE,MF_BYCOMMAND|(r->native_bordered&&r->native_resizable&&!IsIconic(h)&&!IsZoomed(h)?MF_ENABLED:MF_GRAYED));
        EnableMenuItem(menu,SC_MAXIMIZE,MF_BYCOMMAND|(r->native_bordered&&r->native_resizable&&r->native_maximizable&&!IsZoomed(h)?MF_ENABLED:MF_GRAYED));
        EnableMenuItem(menu,SC_MINIMIZE,MF_BYCOMMAND|(r->native_bordered&&r->native_minimizable&&!IsIconic(h)?MF_ENABLED:MF_GRAYED));
    }
    return result;
}
case WM_SETCURSOR:if(LOWORD(l)==HTCLIENT){auto* r=NativeOps::record(*p,reinterpret_cast<std::uintptr_t>(h));if(r&&r->relative_active){SetCursor(nullptr);return TRUE;}if(r&&r->cursor_override){SetCursor(reinterpret_cast<HCURSOR>(r->cursor));return TRUE;}}return DefWindowProcW(h,m,w,l);
case WM_SIZING:{
 auto* r=NativeOps::record(*p,reinterpret_cast<std::uintptr_t>(h));if(!r||(!r->aspect.minimum.width&&!r->aspect.maximum.width))return DefWindowProcW(h,m,w,l);
 RECT border{};if(!adjust_frame(h,border,static_cast<DWORD>(GetWindowLongPtrW(h,GWL_STYLE)),static_cast<DWORD>(GetWindowLongPtrW(h,GWL_EXSTYLE))))return DefWindowProcW(h,m,w,l);
 auto* rect=reinterpret_cast<RECT*>(l);const auto dx=border.right-border.left,dy=border.bottom-border.top;auto cw=std::max<std::int64_t>(1,std::int64_t(rect->right)-rect->left-dx),ch=std::max<std::int64_t>(1,std::int64_t(rect->bottom)-rect->top-dy);auto a=r->aspect;AspectRatio bound{};
 if(a.minimum.width&&cw*a.minimum.height<ch*a.minimum.width)bound=a.minimum;else if(a.maximum.width&&cw*a.maximum.height>ch*a.maximum.width)bound=a.maximum;if(!bound.width)return TRUE;
 if(w==WMSZ_TOP||w==WMSZ_BOTTOM){cw=(ch*bound.width+bound.height/2)/bound.height;cw=std::clamp<std::int64_t>(cw,1,32767);rect->right=rect->left+static_cast<LONG>(cw)+dx;}else {ch=(cw*bound.height+bound.width/2)/bound.width;ch=std::clamp<std::int64_t>(ch,1,32767);if(w==WMSZ_TOPLEFT||w==WMSZ_TOPRIGHT)rect->top=rect->bottom-static_cast<LONG>(ch)-dy;else rect->bottom=rect->top+static_cast<LONG>(ch)+dy;}return TRUE;
}
case WM_GETMINMAXINFO:{auto* r=NativeOps::record(*p,reinterpret_cast<std::uintptr_t>(h));if(r){auto* mm=reinterpret_cast<MINMAXINFO*>(l);auto lim=r->limits;if(!(lim.min_width||lim.min_height||lim.max_width||lim.max_height))return 0;auto style=static_cast<DWORD>(GetWindowLongPtrW(h,GWL_STYLE));auto ex=static_cast<DWORD>(GetWindowLongPtrW(h,GWL_EXSTYLE));RECT border{};if(!adjust_frame(h,border,style,ex))return 0;auto dx=border.right-border.left,dy=border.bottom-border.top;if(lim.min_width)mm->ptMinTrackSize.x=lim.min_width+dx;if(lim.min_height)mm->ptMinTrackSize.y=lim.min_height+dy;if(lim.max_width)mm->ptMaxTrackSize.x=lim.max_width+dx;if(lim.max_height)mm->ptMaxTrackSize.y=lim.max_height+dy;}return 0;}
case WM_PAINT:e.type=EventType::exposed;break;
case WM_DISPLAYCHANGE:e.type=EventType::display_changed;break;
case WM_DPICHANGED:e.type=EventType::dpi_changed;e.a=LOWORD(w);e.b=HIWORD(w);break;
case WM_CLOSE:e.type=EventType::close_requested;NativeOps::event(*p,e);return 0;
case WM_SIZE:{
    auto* r=NativeOps::record(*p,reinterpret_cast<std::uintptr_t>(h));
    if(!r)return DefWindowProcW(h,m,w,l);
    const auto width=static_cast<std::uint32_t>(LOWORD(l)),height=static_cast<std::uint32_t>(HIWORD(l));
    const bool logical_changed=r->state.width!=width||r->state.height!=height;
    const bool pixels_changed=r->state.pixel_width!=width||r->state.pixel_height!=height;
    const bool mode_changed=(w==SIZE_MINIMIZED&&!r->state.minimized)||
        (w==SIZE_MAXIMIZED&&!r->state.maximized)||
        (w==SIZE_RESTORED&&(r->state.minimized||r->state.maximized));
    if(mode_changed){e.type=w==SIZE_MINIMIZED?EventType::minimized:w==SIZE_MAXIMIZED?EventType::maximized:EventType::restored;NativeOps::event(*p,e);}
    e.a=width;e.b=height;
    if(logical_changed){e.type=EventType::resized;NativeOps::event(*p,e);}
    if(pixels_changed){e.type=EventType::pixel_resized;NativeOps::event(*p,e);}
    return DefWindowProcW(h,m,w,l);
}
case WM_SHOWWINDOW:e.type=w?EventType::shown:EventType::hidden;break;
case WM_MOVE:{e.type=EventType::moved;e.a=GET_X_LPARAM(l);e.b=GET_Y_LPARAM(l);auto* r=NativeOps::record(*p,reinterpret_cast<std::uintptr_t>(h));if(r&&r->state.x==e.a&&r->state.y==e.b)return DefWindowProcW(h,m,w,l);break;}
case WM_SETFOCUS:case WM_KILLFOCUS:if(m==WM_KILLFOCUS){if(auto* r=NativeOps::record(*p,reinterpret_cast<std::uintptr_t>(h))){r->high_surrogate=0;if(r->relative_active)(void)NativeOps::relative(*p,reinterpret_cast<std::uintptr_t>(h),false);if(r->confined){ClipCursor(nullptr);r->confined=false;}}}e.type=m==WM_SETFOCUS?EventType::focus_gained:EventType::focus_lost;break;
case WM_KEYDOWN:case WM_SYSKEYDOWN:case WM_KEYUP:case WM_SYSKEYUP:e.type=(m==WM_KEYDOWN||m==WM_SYSKEYDOWN)?EventType::key_down:EventType::key_up;e.native=(static_cast<unsigned long long>(l)>>16)&0x1ff;e.code=static_cast<unsigned>(key_from_win32(static_cast<unsigned>(e.native)));if(w==VK_PAUSE)e.code=static_cast<unsigned>(Key::pause);break;
case WM_CHAR:case WM_UNICHAR:{
 if(m==WM_UNICHAR&&w==UNICODE_NOCHAR)return TRUE;
 auto* r=NativeOps::record(*p,reinterpret_cast<std::uintptr_t>(h));if(!r||!r->text_enabled)return 0;
 auto u=static_cast<std::uint32_t>(w);if(m==WM_CHAR&&u>=0xd800&&u<=0xdbff){r->high_surrogate=static_cast<std::uint16_t>(u);return 0;}
 if(m==WM_CHAR&&u>=0xdc00&&u<=0xdfff){u=r->high_surrogate?0x10000u+((r->high_surrogate-0xd800u)<<10)+(u-0xdc00u):0xfffdu;}
 else if(r->high_surrogate){e.type=EventType::text;e.code=0xfffd;NativeOps::event(*p,e);}
 r->high_surrogate=0;e.type=EventType::text;e.code=u<=0x10ffff?u:0xfffd;break;}
case WM_CLIPBOARDUPDATE:e.type=EventType::clipboard_changed;break;
case WM_DEVICECHANGE:case WM_INPUT_DEVICE_CHANGE:e.type=EventType::device_changed;e.code=static_cast<std::uint32_t>(w);break;
case WM_POINTERDOWN:case WM_POINTERUPDATE:case WM_POINTERUP:{auto id=GET_POINTERID_WPARAM(w);POINTER_INPUT_TYPE type{};if(!GetPointerType(id,&type)||(type!=PT_TOUCH&&type!=PT_PEN))return DefWindowProcW(h,m,w,l);POINTER_INFO info{};if(!GetPointerInfo(id,&info))return DefWindowProcW(h,m,w,l);POINT point=info.ptPixelLocation;if(!ScreenToClient(h,&point))return DefWindowProcW(h,m,w,l);e.a=point.x;e.b=point.y;e.code=id;PointerAttributes a{};bool cancel=(info.pointerFlags&POINTER_FLAG_CANCELED)!=0;
 if(type==PT_TOUCH){POINTER_TOUCH_INFO touch{};if(GetPointerTouchInfo(id,&touch)&&(touch.touchMask&TOUCH_MASK_PRESSURE)){a.has_pressure=true;a.pressure=static_cast<uint16_t>(std::min<std::uint32_t>(touch.pressure,1024u)*65535u/1024u);}e.type=cancel?EventType::touch_cancel:m==WM_POINTERDOWN?EventType::touch_down:m==WM_POINTERUP?EventType::touch_up:EventType::touch_move;}
 else {POINTER_PEN_INFO pen{};if(GetPointerPenInfo(id,&pen)){if(pen.penMask&PEN_MASK_PRESSURE){a.has_pressure=true;a.pressure=static_cast<uint16_t>(std::min<std::uint32_t>(pen.pressure,1024u)*65535u/1024u);}if((pen.penMask&PEN_MASK_TILT_X)&&(pen.penMask&PEN_MASK_TILT_Y)){a.has_tilt=true;a.tilt_x=static_cast<int16_t>(std::clamp<std::int32_t>(pen.tiltX,-90,90)*100);a.tilt_y=static_cast<int16_t>(std::clamp<std::int32_t>(pen.tiltY,-90,90)*100);}}e.type=cancel?EventType::pen_cancel:m==WM_POINTERDOWN?EventType::pen_down:m==WM_POINTERUP?EventType::pen_up:EventType::pen_move;}
 e.native=pack_pointer(a);NativeOps::event(*p,e);return 0;}
case WM_MOUSELEAVE:{if(auto* r=NativeOps::record(*p,reinterpret_cast<std::uintptr_t>(h)))r->mouse_inside=false;e.type=EventType::mouse_leave;break;}
case WM_DROPFILES:{auto drop=reinterpret_cast<HDROP>(w);const auto& cfg=NativeOps::config(*p);if(cfg.drop_handler){auto count=DragQueryFileW(drop,0xffffffff,nullptr,0);for(UINT j=0;j<count;++j){auto length=DragQueryFileW(drop,j,nullptr,0);if(length>=INT_MAX)continue;
 wchar_t small[512];auto* text=length<512?small:new(std::nothrow) wchar_t[static_cast<std::size_t>(length)+1];if(!text)continue;if(DragQueryFileW(drop,j,text,length+1)){auto bytes=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,text,length,nullptr,0,nullptr,nullptr);char local[2048];auto* out=bytes<=2048?local:new(std::nothrow) char[bytes];if(out&&bytes>0&&WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,text,length,out,bytes,nullptr,nullptr))cfg.drop_handler(cfg.drop_context,id,{out,static_cast<std::size_t>(bytes)});if(out!=local)delete[] out;}if(text!=small)delete[] text;}}DragFinish(drop);return 0;}
case WM_MOUSEMOVE:if(auto* r=NativeOps::record(*p,reinterpret_cast<std::uintptr_t>(h));r&&!r->mouse_inside){TRACKMOUSEEVENT track{sizeof(track),TME_LEAVE,h,0};if(TrackMouseEvent(&track)){r->mouse_inside=true;e.type=EventType::mouse_enter;NativeOps::event(*p,e);}}e.type=EventType::mouse_move;e.a=GET_X_LPARAM(l);e.b=GET_Y_LPARAM(l);break;
case WM_LBUTTONDOWN:case WM_LBUTTONUP:case WM_RBUTTONDOWN:case WM_RBUTTONUP:case WM_MBUTTONDOWN:case WM_MBUTTONUP:case WM_XBUTTONDOWN:case WM_XBUTTONUP:e.a=GET_X_LPARAM(l);e.b=GET_Y_LPARAM(l);e.type=(m==WM_LBUTTONDOWN||m==WM_RBUTTONDOWN||m==WM_MBUTTONDOWN||m==WM_XBUTTONDOWN)?EventType::mouse_down:EventType::mouse_up;e.code=(m==WM_LBUTTONDOWN||m==WM_LBUTTONUP)?0:(m==WM_RBUTTONDOWN||m==WM_RBUTTONUP)?2:(m==WM_MBUTTONDOWN||m==WM_MBUTTONUP)?1:GET_XBUTTON_WPARAM(w)==XBUTTON1?3:4;break;
case WM_MOUSEWHEEL:case WM_MOUSEHWHEEL:e.type=EventType::scroll;if(m==WM_MOUSEWHEEL)e.b=GET_WHEEL_DELTA_WPARAM(w);else e.a=GET_WHEEL_DELTA_WPARAM(w);break;
case WM_INPUT:{
    RAWINPUT raw{};UINT size=sizeof(raw);const auto n=GetRawInputData(reinterpret_cast<HRAWINPUT>(l),RID_INPUT,&raw,&size,sizeof(RAWINPUTHEADER));if(n!=UINT(-1)&&n>=sizeof(RAWINPUTHEADER))deliver_raw(*p,id,raw);
    // GetRawInputData above consumes the current packet. GetRawInputBuffer only
    // sees subsequent queued packets; never call the batch reader for multi-window
    // applications because RAWINPUTHEADER does not contain the target HWND.
    if(NativeOps::config(*p).raw_batch&&NativeOps::window_count(*p)==1&&GetForegroundWindow()==h)drain_raw_batch(*p,id);
    return DefWindowProcW(h,m,w,l);}
case WM_IME_COMPOSITION:{const auto& cfg=NativeOps::config(*p);if(auto* rec=NativeOps::record(*p,reinterpret_cast<std::uintptr_t>(h));rec&&rec->text_enabled&&cfg.composition_handler&&(l&GCS_COMPSTR)){if(auto im=ImmGetContext(h)){
    const auto bytes=ImmGetCompositionStringW(im,GCS_COMPSTR,nullptr,0);const auto cursor=ImmGetCompositionStringW(im,GCS_CURSORPOS,nullptr,0);
    if(bytes>=0&&bytes%sizeof(wchar_t)==0){wchar_t local[256];std::unique_ptr<wchar_t[]> extra;auto* text=local;const auto units=static_cast<std::size_t>(bytes)/sizeof(wchar_t);if(units>std::size(local)){extra.reset(new(std::nothrow) wchar_t[units]);text=extra.get();}
        if(text&&ImmGetCompositionStringW(im,GCS_COMPSTR,text,bytes)==bytes){int n=units?WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,text,int(units),nullptr,0,nullptr,nullptr):0;char small[768];std::unique_ptr<char[]> out;char* utf8=small;if(n>int(sizeof(small))){out.reset(new(std::nothrow) char[n]);utf8=out.get();}if(utf8&&(!units||(n>0&&WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,text,int(units),utf8,n,nullptr,nullptr))))cfg.composition_handler(cfg.composition_context,id,{utf8,static_cast<std::size_t>(n)},cursor>=0?static_cast<std::uint32_t>(cursor):0);}
    }ImmReleaseContext(h,im);}}return DefWindowProcW(h,m,w,l);}
case WM_IME_ENDCOMPOSITION:{const auto& cfg=NativeOps::config(*p);if(auto* rec=NativeOps::record(*p,reinterpret_cast<std::uintptr_t>(h));rec&&rec->text_enabled&&cfg.composition_handler)cfg.composition_handler(cfg.composition_context,id,{},0);return DefWindowProcW(h,m,w,l);}

default:return DefWindowProcW(h,m,w,l);}
NativeOps::event(*p,e);return DefWindowProcW(h,m,w,l);}
}
Status NativeOps::init(Platform& p) noexcept {auto* d=new(std::nothrow) Win;if(!d)return {Error::out_of_memory};d->instance=GetModuleHandleW(nullptr);WNDCLASSEXW c{};c.cbSize=sizeof(c);c.hInstance=d->instance;c.lpfnWndProc=proc;c.lpszClassName=cls;c.hCursor=LoadCursorW(nullptr,MAKEINTRESOURCEW(32512));c.hIcon=LoadIconW(nullptr,MAKEINTRESOURCEW(32512));c.hIconSm=c.hIcon;if(!RegisterClassExW(&c)){auto s=last();delete d;return s;}d->registered=true;data(p)=d;
#if UWF_OPENGL
c.style=CS_OWNDC;c.lpszClassName=gl_cls;if(!RegisterClassExW(&c)){auto s=last();shutdown(p);return s;}d->gl_registered=true;
#endif
if(config(p).raw_mouse||config(p).raw_keyboard){RAWINPUTDEVICE r[2]{};UINT count=0;if(config(p).raw_mouse)r[count++]={1,2,RIDEV_DEVNOTIFY,nullptr};if(config(p).raw_keyboard)r[count++]={1,6,RIDEV_DEVNOTIFY,nullptr};if(!RegisterRawInputDevices(r,count,sizeof(r[0]))){auto s=last();shutdown(p);return s;}}return {};}
void NativeOps::shutdown(Platform& p) noexcept {auto* d=static_cast<Win*>(data(p));if(d->screensaver_inhibited)(void)screensaver(p,false);if(config(p).raw_mouse||config(p).raw_keyboard){RAWINPUTDEVICE r[2]{};UINT count=0;if(config(p).raw_mouse)r[count++]={1,2,RIDEV_REMOVE,nullptr};if(config(p).raw_keyboard)r[count++]={1,6,RIDEV_REMOVE,nullptr};RegisterRawInputDevices(r,count,sizeof(r[0]));}
#if UWF_OPENGL
if(d->gl_registered)UnregisterClassW(gl_cls,d->instance);
#endif
if(d->registered)UnregisterClassW(cls,d->instance);delete d;data(p)=nullptr;}
Result<std::uintptr_t> NativeOps::create(Platform& p,Window id,const WindowDesc& d) noexcept {
    Wide t;if(auto s=t.convert(d.title);!s)return std::unexpected(s);
    const bool popup=d.role!=WindowRole::normal;
    const DWORD style=static_cast<DWORD>(popup?WS_POPUP:window_style(true,d.resizable,d.maximizable,d.minimizable));
    DWORD ex=popup?WS_EX_TOOLWINDOW:0;
    if(d.role==WindowRole::tooltip)ex|=WS_EX_NOACTIVATE;
    RECT r{0,0,static_cast<LONG>(d.width),static_cast<LONG>(d.height)};
    if(!AdjustWindowRectEx(&r,style,FALSE,ex))return std::unexpected(last());
    HWND owner=nullptr;int x=CW_USEDEFAULT,y=CW_USEDEFAULT;
    if(popup){
        owner=reinterpret_cast<HWND>(handle(p,d.parent));POINT origin{};
        if(!owner||!ClientToScreen(owner,&origin))return std::unexpected(last());
        auto xx=std::int64_t(origin.x)+d.offset_x,yy=std::int64_t(origin.y)+d.offset_y;
        if(xx<INT32_MIN||xx>INT32_MAX||yy<INT32_MIN||yy>INT32_MAX)return std::unexpected(Status{Error::invalid_argument});
        x=static_cast<int>(xx);y=static_cast<int>(yy);
    }
    CreateArgs args{&p,id};const wchar_t* class_name=cls;
#if UWF_OPENGL
    if(d.graphics==GraphicsApi::opengl)class_name=gl_cls;
#else
    if(d.graphics==GraphicsApi::opengl)return std::unexpected(Status{Error::unsupported});
#endif
    auto h=CreateWindowExW(ex,class_name,t.p,style,x,y,r.right-r.left,r.bottom-r.top,owner,nullptr,win(p).instance,&args);
    if(!h)return std::unexpected(last());
    auto appearance=apply_theme(h,d.theme);
    if(!appearance&&d.theme!=Theme::system){DestroyWindow(h);return std::unexpected(appearance);}
    if(!d.resizable&&!popup)size_menu(h,false);
    (void)AddClipboardFormatListener(h);
    if(d.visible)ShowWindow(h,d.role==WindowRole::tooltip?SW_SHOWNOACTIVATE:SW_SHOW);
    return reinterpret_cast<std::uintptr_t>(h);
}
Status NativeOps::destroy(Platform& p,std::uintptr_t w) noexcept{auto* r=record(p,w);if(r&&r->confined){ClipCursor(nullptr);r->confined=false;}(void)RemoveClipboardFormatListener(reinterpret_cast<HWND>(w));if(!DestroyWindow(reinterpret_cast<HWND>(w)))return last();if(r){if(r->icon)DestroyIcon(reinterpret_cast<HICON>(r->icon));if(r->cursor_owned&&r->cursor)DestroyCursor(reinterpret_cast<HCURSOR>(r->cursor));}return {};}
Status NativeOps::resize(Platform&,std::uintptr_t w,std::uint32_t a,std::uint32_t b) noexcept {auto h=reinterpret_cast<HWND>(w);RECT r{0,0,static_cast<LONG>(a),static_cast<LONG>(b)};if(!adjust_frame(h,r,static_cast<DWORD>(GetWindowLongPtrW(h,GWL_STYLE)),static_cast<DWORD>(GetWindowLongPtrW(h,GWL_EXSTYLE))))return last();return SetWindowPos(h,nullptr,0,0,r.right-r.left,r.bottom-r.top,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE)?Status{}:last();}
Status NativeOps::show(Platform& p,std::uintptr_t w,bool b) noexcept{auto* r=record(p,w);ShowWindow(reinterpret_cast<HWND>(w),b?(r&&r->role==WindowRole::tooltip?SW_SHOWNOACTIVATE:SW_SHOW):SW_HIDE);return {};}
Status NativeOps::title(Platform&,std::uintptr_t w,std::string_view v) noexcept{Wide t;if(auto s=t.convert(v);!s)return s;return SetWindowTextW(reinterpret_cast<HWND>(w),t.p)?Status{}:last();}
Status NativeOps::poll(Platform& p) noexcept {MSG m;while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE)){if(m.message==WM_QUIT){for(auto& r:p.windows_.view())event(p,{EventType::close_requested,r.state.id});break;}if(auto* rec=record(p,reinterpret_cast<std::uintptr_t>(m.hwnd));!rec||rec->text_enabled)TranslateMessage(&m);DispatchMessageW(&m);}return {};}
void* NativeOps::connection(Platform& p) noexcept{return win(p).instance;}
}

namespace uwf::detail {
Status NativeOps::wait(Platform& p,std::uint32_t ms) noexcept {HANDLE h=reinterpret_cast<HANDLE>(wake_handle(p));auto r=MsgWaitForMultipleObjectsEx(threading_enabled?1:0,threading_enabled?&h:nullptr,ms,QS_ALLINPUT,MWMO_INPUTAVAILABLE);return r==WAIT_FAILED?last():Status{};}
Status NativeOps::action(Platform& p,std::uintptr_t w,WindowAction a,std::int32_t x,std::int32_t y) noexcept {
 auto h=reinterpret_cast<HWND>(w);auto pos=[&](HWND z,int px,int py,int flags){return SetWindowPos(h,z,px,py,0,0,flags|SWP_NOSIZE)?Status{}:last();};
 switch(a){case WindowAction::accept_files:DragAcceptFiles(h,x!=0);return {};
 case WindowAction::focus: return SetForegroundWindow(h)?Status{}:Status{Error::native_failure};
 case WindowAction::mouse_confine:{auto* r=record(p,w);if(!r)return {Error::invalid_window};if(r->relative_active)return {Error::invalid_argument};if(!x){if(r->confined&&!ClipCursor(nullptr))return last();r->confined=false;return {};}if(GetForegroundWindow()!=h)return {Error::invalid_argument};RECT rect{};if(!GetClientRect(h,&rect)||!MapWindowPoints(h,nullptr,reinterpret_cast<POINT*>(&rect),2)){// MapWindowPoints may return zero for an unchanged origin.
 POINT pt{0,0};if(!ClientToScreen(h,&pt)||!GetClientRect(h,&rect))return last();OffsetRect(&rect,pt.x,pt.y);}
 if(!ClipCursor(&rect))return last();r->confined=true;return {};}
 case WindowAction::mouse_passthrough:{auto* r=record(p,w);if(!r)return {Error::invalid_window};auto ex=GetWindowLongPtrW(h,GWL_EXSTYLE);if(x){if(r->passthrough)return {};if(!(ex&WS_EX_LAYERED))r->passthrough_layered=1;SetLastError(0);if(!SetWindowLongPtrW(h,GWL_EXSTYLE,ex|WS_EX_LAYERED|WS_EX_TRANSPARENT)&&GetLastError())return last();if(r->passthrough_layered&&!SetLayeredWindowAttributes(h,0,255,LWA_ALPHA)){auto s=last();SetWindowLongPtrW(h,GWL_EXSTYLE,ex);r->passthrough_layered=0;return s;}r->passthrough=true;}else if(r->passthrough){auto next=ex&~WS_EX_TRANSPARENT;if(r->passthrough_layered)next&=~WS_EX_LAYERED;SetLastError(0);if(!SetWindowLongPtrW(h,GWL_EXSTYLE,next)&&GetLastError())return last();r->passthrough_layered=0;r->passthrough=false;}return {};}
 case WindowAction::mouse_capture:if(auto* r=record(p,w);r&&r->relative_active)return {Error::invalid_argument};if(x){SetCapture(h);return GetCapture()==h?Status{}:last();}if(GetCapture()==h&&!ReleaseCapture())return last();return {};
 case WindowAction::move:return pos(nullptr,x,y,SWP_NOZORDER|SWP_NOACTIVATE);
 case WindowAction::minimize:ShowWindow(h,SW_MINIMIZE);return {};case WindowAction::maximize:ShowWindow(h,SW_MAXIMIZE);return {};case WindowAction::restore:ShowWindow(h,SW_RESTORE);return {};
 case WindowAction::raise:return pos(HWND_TOP,0,0,SWP_NOMOVE);
 case WindowAction::always_on_top:return pos(x?HWND_TOPMOST:HWND_NOTOPMOST,0,0,SWP_NOMOVE|SWP_NOACTIVATE);
 case WindowAction::resizable:case WindowAction::bordered:case WindowAction::maximizable:case WindowAction::minimizable:{
   auto* r=record(p,w);if(!r)return {Error::invalid_window};
   if(r->native_saved[0])return {Error::unsupported};
   const bool bordered=a==WindowAction::bordered?x!=0:r->native_bordered;
   const bool resizable=a==WindowAction::resizable?x!=0:r->native_resizable;
   const bool maximizable=a==WindowAction::maximizable?x!=0:r->native_maximizable;
   const bool minimizable=a==WindowAction::minimizable?x!=0:r->native_minimizable;
   const auto old=GetWindowLongPtrW(h,GWL_STYLE);
   constexpr LONG_PTR mask=static_cast<LONG_PTR>(WS_OVERLAPPEDWINDOW)|WS_POPUP;
   const auto next=(old&~mask)|window_style(bordered,resizable,maximizable,minimizable);
   // Only an actual border transition changes the non-client geometry.
   auto status=change_frame(h,old,next,bordered!=r->native_bordered);
   if(status){r->native_bordered=bordered;r->native_resizable=resizable;r->native_maximizable=maximizable;r->native_minimizable=minimizable;size_menu(h,resizable);}
   return status;
 }
 case WindowAction::fullscreen:{auto* r=record(p,w);if(!r)return {Error::invalid_window};bool enabled=r->native_saved[0]!=0;if(enabled==(x!=0))return {};auto& saved=r->native_saved;
   if(x){RECT old{};MONITORINFO mi{sizeof(mi)};if(!GetWindowRect(h,&old)||!GetMonitorInfoW(MonitorFromWindow(h,MONITOR_DEFAULTTONEAREST),&mi))return last();auto style=GetWindowLongPtrW(h,GWL_STYLE);saved={1,style,old.left,old.top,old.right-old.left,old.bottom-old.top};SetLastError(0);if(!SetWindowLongPtrW(h,GWL_STYLE,(style&~WS_OVERLAPPEDWINDOW)|WS_POPUP)&&GetLastError()){saved[0]=0;return last();}auto m=mi.rcMonitor;if(!SetWindowPos(h,nullptr,m.left,m.top,m.right-m.left,m.bottom-m.top,SWP_NOZORDER|SWP_NOACTIVATE|SWP_FRAMECHANGED)){auto err=last();SetWindowLongPtrW(h,GWL_STYLE,style);saved[0]=0;return err;}}
   else{SetLastError(0);if(!SetWindowLongPtrW(h,GWL_STYLE,static_cast<LONG_PTR>(saved[1]))&&GetLastError())return last();if(!SetWindowPos(h,nullptr,static_cast<int>(saved[2]),static_cast<int>(saved[3]),static_cast<int>(saved[4]),static_cast<int>(saved[5]),SWP_NOZORDER|SWP_NOACTIVATE|SWP_FRAMECHANGED))return last();saved[0]=0;}event(p,{EventType::fullscreen_changed,r->state.id,0,x!=0});return {};}
 case WindowAction::opacity:{if(auto* r=record(p,w))r->passthrough_layered=false;auto ex=GetWindowLongPtrW(h,GWL_EXSTYLE);SetLastError(0);if(!SetWindowLongPtrW(h,GWL_EXSTYLE,ex|WS_EX_LAYERED)&&GetLastError())return last();return SetLayeredWindowAttributes(h,0,static_cast<BYTE>((x*255+500)/1000),LWA_ALPHA)?Status{}:last();}
 default:return {Error::unsupported};}
}
}

namespace uwf::detail {
namespace {
HICON image_handle(ImageView img,bool icon,unsigned x,unsigned y) {
 BITMAPV5HEADER b{};b.bV5Size=sizeof(b);b.bV5Width=static_cast<LONG>(img.width);b.bV5Height=-static_cast<LONG>(img.height);b.bV5Planes=1;b.bV5BitCount=32;b.bV5Compression=BI_BITFIELDS;b.bV5RedMask=0xff0000;b.bV5GreenMask=0xff00;b.bV5BlueMask=0xff;b.bV5AlphaMask=0xff000000;
 void* pixels{};auto color=CreateDIBSection(nullptr,reinterpret_cast<BITMAPINFO*>(&b),DIB_RGB_COLORS,&pixels,nullptr,0);if(!color)return nullptr;
 auto* dst=static_cast<std::uint32_t*>(pixels);(void)premultiply_argb(img.pixels,{dst,img.pixels.size()});
 const auto mask_bytes=((std::size_t(img.width)+15)/16)*2*img.height;auto* bits=new(std::nothrow) unsigned char[mask_bytes]{};if(!bits){DeleteObject(color);SetLastError(ERROR_NOT_ENOUGH_MEMORY);return nullptr;}auto mask=CreateBitmap(img.width,img.height,1,1,bits);delete[] bits;if(!mask){DeleteObject(color);return nullptr;}
 ICONINFO info{icon?TRUE:FALSE,x,y,mask,color};auto result=CreateIconIndirect(&info);DeleteObject(mask);DeleteObject(color);return result;
}
void replace_cursor(Record& r,HCURSOR c,bool owned){auto old=reinterpret_cast<HCURSOR>(r.cursor);bool destroy=r.cursor_owned;r.cursor=reinterpret_cast<std::uintptr_t>(c);r.cursor_owned=owned;r.cursor_override=true;if(!r.relative_active)SetCursor(c);if(destroy&&old)DestroyCursor(old);}
}
Status NativeOps::appearance(Platform& p,std::uintptr_t w,AppearanceAttribute a,std::uint32_t value) noexcept {
    auto h=reinterpret_cast<HWND>(w);
    if(a==AppearanceAttribute::theme){
        auto* r=record(p,w);if(!r)return {Error::invalid_window};
        auto s=apply_theme(h,static_cast<Theme>(value));if(s)r->theme=static_cast<Theme>(value);return s;
    }
    // Documented Windows 11 DWM attributes; older OS versions return unsupported.
    DWORD attribute{};
    switch(a){case AppearanceAttribute::caption_color:attribute=35;break;
      case AppearanceAttribute::caption_text_color:attribute=36;break;
      case AppearanceAttribute::border_color:attribute=34;break;
      case AppearanceAttribute::corners:attribute=33;break;
      case AppearanceAttribute::backdrop:attribute=38;break;
      default:return {Error::unsupported};}
    return dwm_status(DwmSetWindowAttribute(h,attribute,&value,sizeof(value)));
}
Status NativeOps::icon(Platform& p,std::uintptr_t w,ImageView img) noexcept {auto* r=record(p,w);if(!r)return {Error::invalid_window};auto h=image_handle(img,true,0,0);if(!h)return last();auto hwnd=reinterpret_cast<HWND>(w);SendMessageW(hwnd,WM_SETICON,ICON_BIG,reinterpret_cast<LPARAM>(h));SendMessageW(hwnd,WM_SETICON,ICON_SMALL,reinterpret_cast<LPARAM>(h));if(r->icon)DestroyIcon(reinterpret_cast<HICON>(r->icon));r->icon=reinterpret_cast<std::uintptr_t>(h);return {};}
Status NativeOps::cursor(Platform& p,std::uintptr_t w,SystemCursor c) noexcept {auto* r=record(p,w);if(!r)return {Error::invalid_window};constexpr unsigned ids[]={32512,32513,32514,32515,32649,32644,32645,32642,32643,32646,32648};auto h=c==SystemCursor::hidden?nullptr:LoadCursorW(nullptr,MAKEINTRESOURCEW(ids[static_cast<unsigned>(c)]));if(!h&&c!=SystemCursor::hidden)return last();replace_cursor(*r,h,false);return {};}
Status NativeOps::cursor(Platform& p,std::uintptr_t w,ImageView img,std::uint32_t x,std::uint32_t y) noexcept {auto* r=record(p,w);if(!r)return {Error::invalid_window};auto h=image_handle(img,false,x,y);if(!h)return last();replace_cursor(*r,reinterpret_cast<HCURSOR>(h),true);return {};}
Status NativeOps::flash(Platform&,std::uintptr_t w,Attention a) noexcept {FLASHWINFO f{sizeof(f),reinterpret_cast<HWND>(w),a==Attention::cancel?FLASHW_STOP:a==Attention::brief?FLASHW_ALL:FLASHW_ALL|FLASHW_TIMERNOFG,a==Attention::brief?3u:0u,0};FlashWindowEx(&f);return {};}
Status NativeOps::limits(Platform&,std::uintptr_t,SizeLimits) noexcept{return {};}
Status NativeOps::relative(Platform& p,std::uintptr_t w,bool enabled) noexcept {
 auto h=reinterpret_cast<HWND>(w);auto* r=record(p,w);if(!r)return {Error::invalid_window};
 if(!enabled){if(!r->relative_active)return {};if(!ClipCursor(nullptr))return last();r->relative_active=false;SetCursor(r->cursor_override?reinterpret_cast<HCURSOR>(r->cursor):LoadCursorW(nullptr,MAKEINTRESOURCEW(32512)));return {};}
 if(!config(p).raw_mouse)return {Error::unsupported};if(GetForegroundWindow()!=h)return {Error::not_ready};if(r->confined||GetCapture())return {Error::invalid_argument};
 RECT bounds{};POINT origin{};if(!GetClientRect(h,&bounds)||!ClientToScreen(h,&origin))return last();if(bounds.right<=bounds.left||bounds.bottom<=bounds.top)return {Error::not_ready};OffsetRect(&bounds,origin.x,origin.y);if(!ClipCursor(&bounds))return last();r->relative_active=true;SetCursor(nullptr);return {};
}
Result<GlobalPointer> NativeOps::global_pointer(Platform&) noexcept {POINT pt{};if(!GetCursorPos(&pt))return std::unexpected(last());GlobalPointer s{pt.x,pt.y,0,31};const bool swapped=GetSystemMetrics(SM_SWAPBUTTON)!=0;const int keys[]={swapped?VK_RBUTTON:VK_LBUTTON,VK_MBUTTON,swapped?VK_LBUTTON:VK_RBUTTON,VK_XBUTTON1,VK_XBUTTON2};for(unsigned i=0;i<5;++i)if(GetAsyncKeyState(keys[i])&0x8000)s.buttons|=1u<<i;return s;}
Status NativeOps::warp_global(Platform&,std::int32_t x,std::int32_t y) noexcept {return SetCursorPos(x,y)?Status{}:last();}
Status NativeOps::warp(Platform&,std::uintptr_t w,std::int32_t x,std::int32_t y) noexcept {POINT pt{x,y};if(!ClientToScreen(reinterpret_cast<HWND>(w),&pt))return last();return SetCursorPos(pt.x,pt.y)?Status{}:last();}
}

namespace uwf::detail {
Status NativeOps::progress(Platform&,std::uintptr_t w,ProgressState state,std::uint32_t value) noexcept {
 // No persistent COM object or COM initialization in the hot path. Caller may already own the apartment.
 HRESULT init=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);if(FAILED(init)&&init!=RPC_E_CHANGED_MODE)return {Error::native_failure,init};
 ITaskbarList3* list=nullptr;HRESULT hr=CoCreateInstance(CLSID_TaskbarList,nullptr,CLSCTX_INPROC_SERVER,IID_ITaskbarList3,reinterpret_cast<void**>(&list));
 if(SUCCEEDED(hr)){hr=list->HrInit();auto hwnd=reinterpret_cast<HWND>(w);constexpr TBPFLAG flags[]={TBPF_NOPROGRESS,TBPF_INDETERMINATE,TBPF_NORMAL,TBPF_ERROR,TBPF_PAUSED};if(SUCCEEDED(hr))hr=list->SetProgressState(hwnd,flags[static_cast<unsigned>(state)]);if(SUCCEEDED(hr)&&state>=ProgressState::normal)hr=list->SetProgressValue(hwnd,value,1000);list->Release();}
 if(SUCCEEDED(init))CoUninitialize();return SUCCEEDED(hr)?Status{}:Status{Error::native_failure,hr};
}
}

namespace uwf::detail {
namespace {
Rect rect_of(const RECT& r) noexcept {return {r.left,r.top,static_cast<std::uint32_t>(std::max<LONG>(0,r.right-r.left)),static_cast<std::uint32_t>(std::max<LONG>(0,r.bottom-r.top))};}
struct MonitorWalk {DisplayVisitor visitor;void* context;Status status{};bool stopped{};};
BOOL CALLBACK monitor_visit(HMONITOR monitor,HDC,LPRECT,LPARAM data) {
 auto& c=*reinterpret_cast<MonitorWalk*>(data);MONITORINFOEXW info{};info.cbSize=sizeof(info);
 if(!GetMonitorInfoW(monitor,reinterpret_cast<MONITORINFO*>(&info))){c.status=last();return FALSE;}
 DEVMODEW mode{};mode.dmSize=sizeof(mode);const bool has=EnumDisplaySettingsW(info.szDevice,ENUM_CURRENT_SETTINGS,&mode)!=0;
 DisplayInfo d{};d.id=reinterpret_cast<std::uintptr_t>(monitor);d.bounds=rect_of(info.rcMonitor);d.work_area=rect_of(info.rcWork);d.primary=(info.dwFlags&MONITORINFOF_PRIMARY)!=0;
 if(has){d.pixel_width=mode.dmPelsWidth;d.pixel_height=mode.dmPelsHeight;d.refresh_hz=mode.dmDisplayFrequency>1?static_cast<float>(mode.dmDisplayFrequency):0.f;}
 // Query effective DPI where the OS provides it; zero indicates unavailable.
 auto module=LoadLibraryW(L"shcore.dll");if(module){using Fn=HRESULT(WINAPI*)(HMONITOR,int,UINT*,UINT*);auto fn=reinterpret_cast<Fn>(GetProcAddress(module,"GetDpiForMonitor"));UINT x{},y{};if(fn&&SUCCEEDED(fn(monitor,0,&x,&y)))d.scale=x/96.f;FreeLibrary(module);}
 DISPLAY_DEVICEW device{};device.cb=sizeof(device);char monitor_name[512]{};if(EnumDisplayDevicesW(info.szDevice,0,&device,0)){auto n=WideCharToMultiByte(CP_UTF8,0,device.DeviceString,-1,monitor_name,sizeof(monitor_name),nullptr,nullptr);if(n>1)d.name={monitor_name,static_cast<std::size_t>(n-1)};}
 if(!c.visitor(c.context,d)){c.stopped=true;return FALSE;}return TRUE;
}
}
Status NativeOps::displays(Platform&,DisplayVisitor cb,void* context) noexcept {MonitorWalk walk{cb,context};if(!EnumDisplayMonitors(nullptr,nullptr,monitor_visit,reinterpret_cast<LPARAM>(&walk))&&!walk.stopped&&walk.status)return last();return walk.status;}
Status NativeOps::modes(Platform&,std::uintptr_t id,ModeVisitor cb,void* context) noexcept {MONITORINFOEXW info{};info.cbSize=sizeof(info);if(!GetMonitorInfoW(reinterpret_cast<HMONITOR>(id),reinterpret_cast<MONITORINFO*>(&info)))return last();DEVMODEW current{};current.dmSize=sizeof(current);const bool has_current=EnumDisplaySettingsW(info.szDevice,ENUM_CURRENT_SETTINGS,&current)!=0;for(DWORD i=0;;++i){DEVMODEW mode{};mode.dmSize=sizeof(mode);if(!EnumDisplaySettingsW(info.szDevice,i,&mode))return i?Status{}:Status{Error::native_failure};if(!cb(context,{mode.dmPelsWidth,mode.dmPelsHeight,mode.dmBitsPerPel,mode.dmDisplayFrequency>1?static_cast<float>(mode.dmDisplayFrequency):0.f,std::uintptr_t(i)+1,has_current&&current.dmPelsWidth==mode.dmPelsWidth&&current.dmPelsHeight==mode.dmPelsHeight&&current.dmBitsPerPel==mode.dmBitsPerPel&&current.dmDisplayFrequency==mode.dmDisplayFrequency,false}))return {};}}
Result<WindowMetrics> NativeOps::metrics(Platform&,std::uintptr_t id) noexcept {auto h=reinterpret_cast<HWND>(id);RECT client{},frame{};POINT origin{};if(!GetClientRect(h,&client)||!GetWindowRect(h,&frame)||!ClientToScreen(h,&origin))return std::unexpected(last());OffsetRect(&client,origin.x,origin.y);float scale=0;using Fn=UINT(WINAPI*)(HWND);auto fn=reinterpret_cast<Fn>(GetProcAddress(GetModuleHandleW(L"user32.dll"),"GetDpiForWindow"));if(fn)scale=fn(h)/96.f;return WindowMetrics{rect_of(client),rect_of(frame),scale};}
Status NativeOps::set_clipboard(Platform& p,std::string_view text) noexcept {
 Wide value;if(auto s=value.convert(text);!s)return s;const auto bytes=(std::wcslen(value.p)+1)*sizeof(wchar_t);auto mem=GlobalAlloc(GMEM_MOVEABLE,bytes);if(!mem)return last();auto* dest=GlobalLock(mem);if(!dest){auto s=last();GlobalFree(mem);return s;}std::memcpy(dest,value.p,bytes);GlobalUnlock(mem);
 // OpenClipboard(nullptr) followed by EmptyClipboard cannot establish an owner.
 if(!has_window(p)){GlobalFree(mem);return {Error::invalid_window};}auto owner=reinterpret_cast<HWND>(p.windows_[0].native);if(!OpenClipboard(owner)){auto s=last();GlobalFree(mem);return s;}
 Status s{};if(!EmptyClipboard()||!SetClipboardData(CF_UNICODETEXT,mem)){s=last();GlobalFree(mem);}CloseClipboard();return s;
}
Result<std::size_t> NativeOps::clipboard(Platform&,std::span<char> dest) noexcept {
 if(!OpenClipboard(nullptr))return std::unexpected(last());auto mem=GetClipboardData(CF_UNICODETEXT);if(!mem){auto s=last();CloseClipboard();return std::unexpected(s);}auto* text=static_cast<const wchar_t*>(GlobalLock(mem));if(!text){auto s=last();CloseClipboard();return std::unexpected(s);}
 auto max=GlobalSize(mem)/sizeof(wchar_t);std::size_t n=0;while(n<max&&text[n])++n;Status s{};int bytes=0;if(n==max||n>INT_MAX)s={Error::invalid_argument};else if(n){bytes=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,text,static_cast<int>(n),nullptr,0,nullptr,nullptr);if(!bytes)s=last();}
 if(s&&!dest.empty()){if(dest.size()<static_cast<std::size_t>(bytes))s={Error::buffer_too_small,bytes};else if(bytes&&!WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,text,static_cast<int>(n),dest.data(),bytes,nullptr,nullptr))s=last();}
 GlobalUnlock(mem);CloseClipboard();if(!s)return std::unexpected(s);return static_cast<std::size_t>(bytes);
}
}

namespace uwf::detail {
namespace {
// Registered formats retain their conventional external byte representation. A
// private size table supplies exact lengths for uwf-produced arbitrary binary data,
// since GlobalSize can be larger than the requested allocation.
struct ClipboardLength {std::uint64_t size{};std::uint32_t format{};std::uint32_t reserved{};};
struct ClipboardBlock {UINT format{};HGLOBAL memory{};};
UINT length_format() noexcept {return RegisterClipboardFormatW(L"uwf.clipboard.length.v1");}
Result<UINT> native_mime(std::string_view mime) noexcept {
 if(mime=="text/plain"||mime=="text/plain;charset=utf-8")return UINT(CF_UNICODETEXT);
 if(mime=="image/png"){auto f=RegisterClipboardFormatW(L"PNG");return f?Result<UINT>{f}:std::unexpected(last());}
 if(mime=="text/html")return std::unexpected(Status{Error::unsupported}); // CF_HTML requires a structured header; do not mislabel data.
 Wide text;if(auto s=text.convert(mime);!s)return std::unexpected(s);auto f=RegisterClipboardFormatW(text.p);return f?Result<UINT>{f}:std::unexpected(last());
}
Result<HGLOBAL> clipboard_block(const void* bytes,std::size_t n) noexcept {
 auto h=GlobalAlloc(GMEM_MOVEABLE|GMEM_ZEROINIT,std::max<std::size_t>(n,1));if(!h)return std::unexpected(last());auto* dst=GlobalLock(h);if(!dst){auto s=last();GlobalFree(h);return std::unexpected(s);}if(n)std::memcpy(dst,bytes,n);GlobalUnlock(h);return h;
}
std::size_t exact_length(UINT format,std::size_t allocation) noexcept {
 auto f=length_format();if(!f)return allocation;auto mem=GetClipboardData(f);if(!mem)return allocation;const auto size=GlobalSize(mem);auto* bytes=static_cast<const std::byte*>(GlobalLock(mem));if(!bytes)return allocation;
 std::size_t result=allocation;std::uint64_t count=0;if(size>=sizeof(count)){std::memcpy(&count,bytes,sizeof(count));if(count<=(size-sizeof(count))/sizeof(ClipboardLength))for(std::uint64_t i=0;i<count;++i){ClipboardLength entry{};std::memcpy(&entry,bytes+sizeof(count)+i*sizeof(entry),sizeof(entry));if(entry.format==format&&entry.reserved==0&&entry.size<=allocation){result=static_cast<std::size_t>(entry.size);break;}}}GlobalUnlock(mem);return result;
}
}
Status NativeOps::set_formats(Platform& p,std::span<const ClipboardFormat> formats) noexcept {
 if(!has_window(p))return {Error::invalid_window};const auto private_format=length_format();if(!private_format)return last();
 Buffer<ClipboardBlock,8> blocks;Buffer<ClipboardLength,8> lengths;
 struct Cleanup {Buffer<ClipboardBlock,8>& blocks;~Cleanup(){for(auto b:blocks.view())if(b.memory)GlobalFree(b.memory);}} cleanup{blocks};
 if(formats.size()==SIZE_MAX||!blocks.reserve(formats.size()+1)||!lengths.reserve(formats.size()))return {Error::out_of_memory};
 for(auto f:formats){auto id=native_mime(f.mime);if(!id)return id.error();if(*id==private_format)return {Error::invalid_argument};for(auto b:blocks.view())if(b.format==*id)return {Error::invalid_argument};
  Result<HGLOBAL> mem=std::unexpected(Status{Error::invalid_argument});
  if(*id==CF_UNICODETEXT){std::string_view text{reinterpret_cast<const char*>(f.bytes.data()),f.bytes.size()};if(text.find('\0')!=text.npos)return {Error::invalid_argument};Wide wide;if(auto s=wide.convert(text);!s)return s;mem=clipboard_block(wide.p,(std::wcslen(wide.p)+1)*sizeof(wchar_t));}
  else {mem=clipboard_block(f.bytes.data(),f.bytes.size());if(mem)(void)lengths.push({f.bytes.size(),*id,0});}
  if(!mem)return mem.error();if(!blocks.push({*id,*mem})){GlobalFree(*mem);return {Error::out_of_memory};}
 }
 if(lengths.size()){const auto n=lengths.size();if(n>(SIZE_MAX-sizeof(std::uint64_t))/sizeof(ClipboardLength))return {Error::out_of_memory};const auto size=sizeof(std::uint64_t)+n*sizeof(ClipboardLength);auto mem=GlobalAlloc(GMEM_MOVEABLE|GMEM_ZEROINIT,size);if(!mem)return last();auto* bytes=static_cast<std::byte*>(GlobalLock(mem));if(!bytes){auto s=last();GlobalFree(mem);return s;}const auto count=static_cast<std::uint64_t>(n);std::memcpy(bytes,&count,sizeof(count));std::memcpy(bytes+sizeof(count),lengths.view().data(),n*sizeof(ClipboardLength));GlobalUnlock(mem);if(!blocks.push({private_format,mem})){GlobalFree(mem);return {Error::out_of_memory};}}
 const auto owner=reinterpret_cast<HWND>(p.windows_[0].native);if(!OpenClipboard(owner))return last();
 Status status{};if(!EmptyClipboard())status=last();else for(auto& b:blocks.view()){if(!SetClipboardData(b.format,b.memory)){status=last();break;}b.memory=nullptr;}
 CloseClipboard();return status;
}
Status NativeOps::set_data(Platform& p,std::string_view m,std::span<const std::byte> bytes) noexcept {ClipboardFormat f{m,bytes};return set_formats(p,{&f,1});}
Status NativeOps::request_data(Platform&,std::string_view m) noexcept {auto f=native_mime(m);if(!f)return f.error();return IsClipboardFormatAvailable(*f)?Status{}:Status{Error::unsupported};}
Result<std::size_t> NativeOps::get_data(Platform& p,std::string_view m,std::span<std::byte> out) noexcept {
 auto f=native_mime(m);if(!f)return std::unexpected(f.error());if(*f==CF_UNICODETEXT)return clipboard(p,{reinterpret_cast<char*>(out.data()),out.size()});
 if(!OpenClipboard(nullptr))return std::unexpected(last());auto mem=GetClipboardData(*f);if(!mem){auto s=last();CloseClipboard();return std::unexpected(s);}const auto allocation=GlobalSize(mem);auto* src=static_cast<const std::byte*>(GlobalLock(mem));if(!src){auto s=last();CloseClipboard();return std::unexpected(s);}const auto n=exact_length(*f,allocation);Status status{};if(!out.empty()){if(out.size()<n)status={Error::buffer_too_small,static_cast<std::int64_t>(n)};else if(n)std::memcpy(out.data(),src,n);}GlobalUnlock(mem);CloseClipboard();if(!status)return std::unexpected(status);return n;
}
}

namespace uwf::detail {Status NativeOps::text_input_rect(Platform&,std::uintptr_t n,Rect r) noexcept {auto h=reinterpret_cast<HWND>(n);auto im=ImmGetContext(h);if(!im)return {Error::unsupported};COMPOSITIONFORM form{};form.dwStyle=CFS_POINT;form.ptCurrentPos={r.x,r.y};BOOL a=ImmSetCompositionWindow(im,&form);CANDIDATEFORM candidate{};candidate.dwStyle=CFS_EXCLUDE;candidate.ptCurrentPos={r.x,static_cast<LONG>(std::int64_t(r.y)+r.height)};candidate.rcArea={r.x,r.y,static_cast<LONG>(std::int64_t(r.x)+r.width),static_cast<LONG>(std::int64_t(r.y)+r.height)};BOOL b=ImmSetCandidateWindow(im,&candidate);ImmReleaseContext(h,im);return a&&b?Status{}:Status{Error::native_failure};}}

namespace uwf::detail {
Status NativeOps::aspect(Platform&,std::uintptr_t,AspectLimits) noexcept{return {};}
Status NativeOps::transient(Platform&,std::uintptr_t w,std::uintptr_t parent) noexcept {SetLastError(0);auto r=SetWindowLongPtrW(reinterpret_cast<HWND>(w),GWLP_HWNDPARENT,static_cast<LONG_PTR>(parent));return !r&&GetLastError()?last():Status{};}
Status NativeOps::screensaver(Platform& p,bool b) noexcept {auto& d=win(p);if(d.screensaver_inhibited==b)return {};if(!SetThreadExecutionState(ES_CONTINUOUS|(b?ES_DISPLAY_REQUIRED:0)))return last();d.screensaver_inhibited=b;return {};}
}

namespace uwf::detail {
Status NativeOps::shape(Platform&,std::uintptr_t w,std::optional<ImageView> image,std::uint8_t threshold) noexcept {auto h=reinterpret_cast<HWND>(w);if(!image)return SetWindowRgn(h,nullptr,TRUE)?Status{}:last();Buffer<RECT,64> runs;auto s=alpha_runs(*image,threshold,[&](auto x,auto y,auto len){return runs.push({static_cast<LONG>(x),static_cast<LONG>(y),static_cast<LONG>(x+len),static_cast<LONG>(y+1)});});if(!s)return s;HRGN region{};if(!runs.size())region=CreateRectRgn(0,0,0,0);else{auto bytes=std::uint64_t(runs.size())*sizeof(RECT)+sizeof(RGNDATAHEADER);if(bytes>UINT32_MAX)return {Error::unsupported};auto* data=new(std::nothrow) std::byte[static_cast<std::size_t>(bytes)];if(!data)return {Error::out_of_memory};auto* header=reinterpret_cast<RGNDATAHEADER*>(data);*header={sizeof(RGNDATAHEADER),RDH_RECTANGLES,static_cast<DWORD>(runs.size()),static_cast<DWORD>(runs.size()*sizeof(RECT)),{0,0,static_cast<LONG>(image->width),static_cast<LONG>(image->height)}};std::memcpy(data+sizeof(*header),runs.view().data(),runs.size()*sizeof(RECT));region=ExtCreateRegion(nullptr,static_cast<DWORD>(bytes),reinterpret_cast<RGNDATA*>(data));delete[] data;}if(!region)return last();if(!SetWindowRgn(h,region,TRUE)){auto s=last();DeleteObject(region);return s;}return {};}
}

namespace uwf::detail {
Result<std::size_t> NativeOps::icc_profile(Platform&,std::uintptr_t w,std::span<std::byte> output) noexcept {
    MONITORINFOEXW monitor{};monitor.cbSize=sizeof(monitor);if(!GetMonitorInfoW(MonitorFromWindow(reinterpret_cast<HWND>(w),MONITOR_DEFAULTTONEAREST),reinterpret_cast<MONITORINFO*>(&monitor)))return std::unexpected(last());
    HDC dc=CreateDCW(L"DISPLAY",monitor.szDevice,nullptr,nullptr);if(!dc)return std::unexpected(last());DWORD len=0;GetICMProfileW(dc,&len,nullptr);if(!len){auto s=last();DeleteDC(dc);return std::unexpected(s);}
    wchar_t local[512];auto* path=local;std::unique_ptr<wchar_t[]> extra;if(len>std::size(local)){extra.reset(new(std::nothrow) wchar_t[len]);if(!extra){DeleteDC(dc);return std::unexpected(Status{Error::out_of_memory});}path=extra.get();}if(!GetICMProfileW(dc,&len,path)){auto s=last();DeleteDC(dc);return std::unexpected(s);}DeleteDC(dc);
    HANDLE file=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);if(file==INVALID_HANDLE_VALUE)return std::unexpected(last());LARGE_INTEGER size{};if(!GetFileSizeEx(file,&size)){auto s=last();CloseHandle(file);return std::unexpected(s);}if(size.QuadPart<0||static_cast<std::uint64_t>(size.QuadPart)>SIZE_MAX){CloseHandle(file);return std::unexpected(Status{Error::unsupported});}auto n=static_cast<std::size_t>(size.QuadPart);
    if(!output.empty()){if(output.size()<n){CloseHandle(file);return std::unexpected(Status{Error::buffer_too_small,static_cast<std::int64_t>(n)});}for(std::size_t off=0;off<n;){DWORD got=0;auto chunk=static_cast<DWORD>(std::min<std::size_t>(n-off,1u<<20));if(!ReadFile(file,output.data()+off,chunk,&got,nullptr)||!got){auto s=last();CloseHandle(file);return std::unexpected(s);}off+=got;}}CloseHandle(file);return n;
}
}

namespace uwf::detail {
Status NativeOps::modal(Platform& p,std::uintptr_t w,bool enabled) noexcept {
    auto* r=record(p,w);if(!r||!r->transient_parent)return {Error::invalid_argument};
    auto* parent=p.find(r->transient_parent);if(!parent)return {Error::invalid_window};
    const auto h=reinterpret_cast<HWND>(w),owner=reinterpret_cast<HWND>(parent->native);
    if(!IsWindow(h)||!IsWindow(owner))return {Error::invalid_window};
    if(enabled){
        if(!IsWindowVisible(h))return {Error::invalid_argument};
        for(auto& candidate:p.windows_.view())if(&candidate!=r&&candidate.modal&&candidate.transient_parent==parent->state.id)return {Error::invalid_argument};
        const bool was_enabled=IsWindowEnabled(owner)!=FALSE;
        if(was_enabled){EnableWindow(owner,FALSE);if(IsWindowEnabled(owner))return {Error::native_failure};}
        r->modal_restore_enabled=was_enabled;
        // Foreground activation is best effort, subject to OS focus policy.
        (void)SetForegroundWindow(h);
    }else if(r->modal_restore_enabled){
        EnableWindow(owner,TRUE);if(!IsWindowEnabled(owner))return {Error::native_failure};
        r->modal_restore_enabled=false;
    }
    return {};
}
}

namespace uwf::detail {
Status NativeOps::formats(Platform&,ClipboardFormatVisitor visitor,void* context) noexcept {
    if(!OpenClipboard(nullptr))return last();
    struct Close {~Close(){CloseClipboard();}} close;
    UINT id=0;bool keep=true;const auto private_id=length_format();
    for(;;){
        SetLastError(0);id=EnumClipboardFormats(id);
        if(!id){auto error=GetLastError();return error?Status{Error::native_failure,error}:Status{};}
        if(id==CF_UNICODETEXT)keep=visitor(context,"text/plain;charset=utf-8");
        else if(id>=0xC000&&id!=private_id){
            wchar_t name[256]{};auto n=GetClipboardFormatNameW(id,name,256);
            if(n>0){char utf8[1024]{};auto bytes=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,name,n,utf8,sizeof utf8,nullptr,nullptr);
                if(bytes>0){std::string_view m{utf8,static_cast<std::size_t>(bytes)};if(m=="PNG")keep=visitor(context,"image/png");else if(m.size()<=255&&m.find('/')!=m.npos)keep=visitor(context,m);}
            }
        }
        if(!keep)return {};
    }
}
}
