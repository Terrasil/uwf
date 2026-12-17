#pragma once
#include <uwf/platform.hpp>
// No D3D/DXGI/Windows headers in consumers that only need the window API.
struct IDXGIFactory2;
struct ID3D12CommandQueue;
struct IDXGISwapChain1;
struct DXGI_SWAP_CHAIN_DESC1;
namespace uwf::dx12 {
// This reports DXGI tearing support, not actual per-monitor VRR.
[[nodiscard]] Result<bool> tearing_supported(IDXGIFactory2*) noexcept;
// Checks present support before changing interpretation of the swapchain pixels.
[[nodiscard]] Status set_color_space(IDXGISwapChain1*,ColorSpace) noexcept;
// Caller owns the factory, DIRECT command queue and returned COM reference.
// Swapchain buffers, synchronization, Present and Release remain caller-owned.
[[nodiscard]] Result<IDXGISwapChain1*> create_swapchain(NativeHandle,IDXGIFactory2*,ID3D12CommandQueue*,const DXGI_SWAP_CHAIN_DESC1&) noexcept;
[[nodiscard]] inline Result<IDXGISwapChain1*> create_swapchain(Platform& p,Window w,IDXGIFactory2* f,ID3D12CommandQueue* q,const DXGI_SWAP_CHAIN_DESC1& d) noexcept {auto h=p.native_handle(w);if(!h)return std::unexpected(h.error());return create_swapchain(*h,f,q,d);}
}
