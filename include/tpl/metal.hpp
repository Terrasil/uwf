#pragma once
#include <tpl/platform.hpp>
namespace tpl::metal {
// Borrowed CAMetalLayer, created by the native Cocoa backend or supplied by the UIKit host.
// No Metal device, renderer or command queue is created by tpl. Owner-thread query.
[[nodiscard]] inline Result<void*> layer(Platform& p,Window w) noexcept {
    auto h=p.native_handle(w);if(!h)return std::unexpected(h.error());
    if(h->backend!=Backend::cocoa&&h->backend!=Backend::uikit)return std::unexpected(Status{Error::unsupported});
    if(!h->window)return std::unexpected(Status{Error::not_ready});return reinterpret_cast<void*>(h->window);
}
}
