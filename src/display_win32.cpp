#include "native.hpp"
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <dxgi1_6.h>
#include <memory>
#include <cmath>
#include <cwchar>
namespace uwf::detail {
namespace {
struct Release {template<class T> void operator()(T* p)const noexcept {if(p)p->Release();}};
template<class T>using Com=std::unique_ptr<T,Release>;
Status winerror() noexcept{return {Error::native_failure,GetLastError()};}
Status advanced_color(const wchar_t* name,DisplayCapabilities& d,std::optional<bool> set_hdr={}) noexcept {
    // The GDI source may drive multiple cloned targets: do not report one as the other.
    for(int retry=0;retry<3;++retry){UINT32 np=0,nm=0;auto rc=GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS,&np,&nm);if(rc!=ERROR_SUCCESS)return {Error::native_failure,rc};
        auto paths=std::unique_ptr<DISPLAYCONFIG_PATH_INFO[]>(new(std::nothrow) DISPLAYCONFIG_PATH_INFO[np]);auto modes=std::unique_ptr<DISPLAYCONFIG_MODE_INFO[]>(new(std::nothrow) DISPLAYCONFIG_MODE_INFO[nm]);if(!paths||!modes)return {Error::out_of_memory};
        rc=QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS,&np,paths.get(),&nm,modes.get(),nullptr);if(rc==ERROR_INSUFFICIENT_BUFFER)continue;if(rc!=ERROR_SUCCESS)return {Error::native_failure,rc};
        const DISPLAYCONFIG_PATH_INFO* selected=nullptr;
        for(UINT32 i=0;i<np;++i){auto& p=paths[i];DISPLAYCONFIG_SOURCE_DEVICE_NAME source{};source.header.type=DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME;source.header.size=sizeof(source);source.header.adapterId=p.sourceInfo.adapterId;source.header.id=p.sourceInfo.id;if(DisplayConfigGetDeviceInfo(&source.header)==ERROR_SUCCESS&&std::wcscmp(source.viewGdiDeviceName,name)==0){if(selected)return {Error::unsupported};selected=&p;}}
        if(!selected)return {Error::unsupported};
        // DISPLAYCONFIG_GET_ADVANCED_COLOR_INFO ABI: type 9, value, encoding, bpc.
        // Use the documented ABI to permit older MinGW headers. Its enabled bit
        // means Advanced Color, not necessarily HDR (Advanced Color SDR exists).
        struct AdvancedColor {DISPLAYCONFIG_DEVICE_INFO_HEADER header;UINT32 value;UINT32 encoding;UINT32 bits;};
        AdvancedColor q{};q.header.type=static_cast<DISPLAYCONFIG_DEVICE_INFO_TYPE>(9);q.header.size=sizeof(q);q.header.adapterId=selected->targetInfo.adapterId;q.header.id=selected->targetInfo.id;
        if(DisplayConfigGetDeviceInfo(&q.header)==ERROR_SUCCESS){if(q.bits)d.bits_per_component=q.bits;}
        switch(selected->targetInfo.rotation){case DISPLAYCONFIG_ROTATION_IDENTITY:d.rotation=DisplayRotation::normal;break;case DISPLAYCONFIG_ROTATION_ROTATE90:d.rotation=DisplayRotation::rotate90;break;case DISPLAYCONFIG_ROTATION_ROTATE180:d.rotation=DisplayRotation::rotate180;break;case DISPLAYCONFIG_ROTATION_ROTATE270:d.rotation=DisplayRotation::rotate270;break;default:break;}
        // Win11 HDR-specific ABI (wingdi.h, MinGW headers e33940a2). Query first;
        // never fall back to the ambiguous legacy Advanced Color setter.
        struct Color2 {DISPLAYCONFIG_DEVICE_INFO_HEADER header;UINT32 value,encoding,bits,mode;};
        Color2 v{};v.header=q.header;v.header.type=static_cast<DISPLAYCONFIG_DEVICE_INFO_TYPE>(15);v.header.size=sizeof(v);
        auto status=DisplayConfigGetDeviceInfo(&v.header);
        if(status==ERROR_SUCCESS){d.hdr_supported=(v.value&16)?Support::yes:Support::no;d.wide_color_supported=(v.value&64)?Support::yes:Support::no;d.hdr_active=v.mode==2?Support::yes:Support::no;if(v.bits)d.bits_per_component=v.bits;
            if(set_hdr){if(d.hdr_supported!=Support::yes)return {Error::unsupported};struct SetHdr {DISPLAYCONFIG_DEVICE_INFO_HEADER header;UINT32 value;};SetHdr set{};set.header=v.header;set.header.type=static_cast<DISPLAYCONFIG_DEVICE_INFO_TYPE>(16);set.header.size=sizeof(set);set.value=*set_hdr?1:0;auto rc=DisplayConfigSetDeviceInfo(&set.header);return rc==ERROR_SUCCESS?Status{}:Status{Error::native_failure,rc};}
        }else if(set_hdr)return {Error::unsupported,status};
        struct White {DISPLAYCONFIG_DEVICE_INFO_HEADER header;ULONG level;};White white{};white.header=q.header;white.header.type=static_cast<DISPLAYCONFIG_DEVICE_INFO_TYPE>(11);white.header.size=sizeof(white);if(DisplayConfigGetDeviceInfo(&white.header)==ERROR_SUCCESS&&white.level)d.sdr_white_nits=80.f*white.level/1000.f;
        return {};
    }
    return {Error::not_ready};
}
}
Result<DisplayCapabilities> NativeOps::display_caps(Platform&,std::uintptr_t id) noexcept {
    auto monitor=reinterpret_cast<HMONITOR>(id);MONITORINFOEXW mi{};mi.cbSize=sizeof(mi);if(!GetMonitorInfoW(monitor,reinterpret_cast<MONITORINFO*>(&mi)))return std::unexpected(winerror());
    DisplayCapabilities d{};(void)advanced_color(mi.szDevice,d);
    // Only on explicit query: factory, adapters and outputs are not retained.
    IDXGIFactory1* raw=nullptr;auto hr=CreateDXGIFactory1(__uuidof(IDXGIFactory1),reinterpret_cast<void**>(&raw));if(FAILED(hr))return std::unexpected(Status{Error::native_failure,hr});Com<IDXGIFactory1> factory(raw);
    for(UINT i=0;;++i){IDXGIAdapter1* a=nullptr;hr=factory->EnumAdapters1(i,&a);if(hr==DXGI_ERROR_NOT_FOUND)break;if(FAILED(hr))return std::unexpected(Status{Error::native_failure,hr});Com<IDXGIAdapter1> adapter(a);
        for(UINT j=0;;++j){IDXGIOutput* o=nullptr;hr=adapter->EnumOutputs(j,&o);if(hr==DXGI_ERROR_NOT_FOUND)break;if(FAILED(hr))return std::unexpected(Status{Error::native_failure,hr});Com<IDXGIOutput> output(o);DXGI_OUTPUT_DESC desc{};if(FAILED(output->GetDesc(&desc))||desc.Monitor!=monitor)continue;
            IDXGIOutput6* out6=nullptr;if(FAILED(output->QueryInterface(__uuidof(IDXGIOutput6),reinterpret_cast<void**>(&out6))))return d;Com<IDXGIOutput6> ext(out6);DXGI_OUTPUT_DESC1 v{};hr=ext->GetDesc1(&v);if(FAILED(hr))return std::unexpected(Status{Error::native_failure,hr});
            if(v.BitsPerColor)d.bits_per_component=v.BitsPerColor;
            if(v.MaxLuminance>0){d.min_luminance_nits=v.MinLuminance;d.max_luminance_nits=v.MaxLuminance;}if(v.MaxFullFrameLuminance>0)d.max_full_frame_nits=v.MaxFullFrameLuminance;
            if(v.RedPrimary[0]>0&&v.GreenPrimary[1]>0&&v.BluePrimary[0]>0&&v.WhitePoint[1]>0)d.primaries=ColorPrimaries{{v.RedPrimary[0],v.RedPrimary[1]},{v.GreenPrimary[0],v.GreenPrimary[1]},{v.BluePrimary[0],v.BluePrimary[1]},{v.WhitePoint[0],v.WhitePoint[1]}};
            if(v.ColorSpace==DXGI_COLOR_SPACE_RGB_FULL_G2084_NONE_P2020){d.hdr_active=Support::yes;d.hdr_supported=Support::yes;d.hdr_pq=Support::yes;d.active_color_space=ColorSpace::rec2020_pq;}
            else if(v.ColorSpace==DXGI_COLOR_SPACE_RGB_FULL_G22_NONE_P709){if(d.hdr_active==Support::unknown)d.hdr_active=Support::no;d.active_color_space=ColorSpace::srgb;}
            // Tearing support is not per-monitor VRR support. Keep both VRR fields unknown.
            return d;
        }
    }
    return d;
}
Status NativeOps::change_hdr(Platform&,std::uintptr_t id,bool enabled) noexcept {MONITORINFOEXW mi{};mi.cbSize=sizeof(mi);if(!GetMonitorInfoW(reinterpret_cast<HMONITOR>(id),reinterpret_cast<MONITORINFO*>(&mi)))return winerror();DisplayCapabilities d{};return advanced_color(mi.szDevice,d,enabled);}
Status NativeOps::change_mode(Platform&,std::uintptr_t id,const DisplayMode& m) noexcept {
    MONITORINFOEXW info{};info.cbSize=sizeof(info);if(!GetMonitorInfoW(reinterpret_cast<HMONITOR>(id),reinterpret_cast<MONITORINFO*>(&info)))return winerror();
    // Use an enumerated DEVMODE, preserving orientation and other native fields.
    for(DWORD i=0;;++i){DEVMODEW mode{};mode.dmSize=sizeof(mode);if(!EnumDisplaySettingsW(info.szDevice,i,&mode))return {Error::invalid_argument};
        if(mode.dmPelsWidth!=m.width||mode.dmPelsHeight!=m.height||(m.bits_per_pixel&&mode.dmBitsPerPel!=m.bits_per_pixel)||(m.refresh_hz>0&&std::abs(float(mode.dmDisplayFrequency)-m.refresh_hz)>0.01f)||(m.native_id&&m.native_id!=std::uintptr_t(i)+1))continue;
        mode.dmFields=DM_PELSWIDTH|DM_PELSHEIGHT|DM_BITSPERPEL|DM_DISPLAYFREQUENCY;
        auto rc=ChangeDisplaySettingsExW(info.szDevice,&mode,nullptr,CDS_TEST,nullptr);if(rc!=DISP_CHANGE_SUCCESSFUL)return {Error::native_failure,rc};
        rc=ChangeDisplaySettingsExW(info.szDevice,&mode,nullptr,0,nullptr);return rc==DISP_CHANGE_SUCCESSFUL?Status{}:Status{Error::native_failure,rc};
    }
}
}
