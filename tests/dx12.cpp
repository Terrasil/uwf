#include <uwf/uwf.hpp>
#include <type_traits>
using Signature=uwf::Result<IDXGISwapChain1*>(*)(uwf::NativeHandle,IDXGIFactory2*,ID3D12CommandQueue*,const DXGI_SWAP_CHAIN_DESC1&) noexcept;
static_assert(std::is_same_v<decltype(static_cast<Signature>(&uwf::dx12::create_swapchain)),Signature>);
int main(){return 0;}
