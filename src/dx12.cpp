#include <uwf/dx12.hpp>
#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <dxgi1_5.h>
#include <d3d12.h>
#endif
namespace uwf::dx12 {
Result<IDXGISwapChain1*> create_swapchain(NativeHandle h,IDXGIFactory2* f,ID3D12CommandQueue* q,const DXGI_SWAP_CHAIN_DESC1& d) noexcept {
#if defined(_WIN32)
    if(h.backend!=Backend::win32)return std::unexpected(Status{Error::unsupported});
    if(!h.window||!f||!q||q->GetDesc().Type!=D3D12_COMMAND_LIST_TYPE_DIRECT)return std::unexpected(Status{Error::invalid_argument});
    IDXGISwapChain1* chain=nullptr;const auto hr=f->CreateSwapChainForHwnd(q,reinterpret_cast<HWND>(h.window),&d,nullptr,nullptr,&chain);
    if(FAILED(hr))return std::unexpected(Status{Error::native_failure,hr});return chain;
#else
    (void)h;(void)f;(void)q;(void)d;return std::unexpected(Status{Error::unsupported});
#endif
}
Result<bool> tearing_supported(IDXGIFactory2* factory) noexcept {
    if(!factory)return std::unexpected(Status{Error::invalid_argument});
#if defined(_WIN32)
    IDXGIFactory5* f=nullptr;auto hr=factory->QueryInterface(__uuidof(IDXGIFactory5),reinterpret_cast<void**>(&f));if(FAILED(hr))return std::unexpected(Status{Error::unsupported,hr});BOOL supported=FALSE;hr=f->CheckFeatureSupport(DXGI_FEATURE_PRESENT_ALLOW_TEARING,&supported,sizeof(supported));f->Release();if(FAILED(hr))return std::unexpected(Status{Error::native_failure,hr});return supported!=FALSE;
#else
    return std::unexpected(Status{Error::unsupported});
#endif
}
Status set_color_space(IDXGISwapChain1* chain,ColorSpace color) noexcept {
    if(!chain)return {Error::invalid_argument};
#if defined(_WIN32)
    DXGI_COLOR_SPACE_TYPE space{};switch(color){case ColorSpace::srgb:space=DXGI_COLOR_SPACE_RGB_FULL_G22_NONE_P709;break;case ColorSpace::linear_srgb:space=DXGI_COLOR_SPACE_RGB_FULL_G10_NONE_P709;break;case ColorSpace::rec2020_pq:space=DXGI_COLOR_SPACE_RGB_FULL_G2084_NONE_P2020;break;default:return {Error::unsupported};}
    IDXGISwapChain3* s=nullptr;auto hr=chain->QueryInterface(__uuidof(IDXGISwapChain3),reinterpret_cast<void**>(&s));if(FAILED(hr))return {Error::unsupported,hr};UINT support=0;hr=s->CheckColorSpaceSupport(space,&support);if(SUCCEEDED(hr)&&!(support&DXGI_SWAP_CHAIN_COLOR_SPACE_SUPPORT_FLAG_PRESENT)){s->Release();return {Error::unsupported};}if(SUCCEEDED(hr))hr=s->SetColorSpace1(space);s->Release();return SUCCEEDED(hr)?Status{}:Status{Error::native_failure,hr};
#else
    (void)color;return {Error::unsupported};
#endif
}
}
