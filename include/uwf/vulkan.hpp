#pragma once
// Optional WSI adapter. No loader linkage required: caller supplies GIPA.
#include <uwf/platform.hpp>
#include <vulkan/vulkan_core.h>
namespace uwf::vulkan {
inline constexpr const char* win_extensions[]={"VK_KHR_surface","VK_KHR_win32_surface"};
inline constexpr const char* xcb_extensions[]={"VK_KHR_surface","VK_KHR_xcb_surface"};
inline constexpr const char* wayland_extensions[]={"VK_KHR_surface","VK_KHR_wayland_surface"};
inline constexpr const char* android_extensions[]={"VK_KHR_surface","VK_KHR_android_surface"};
inline constexpr const char* metal_extensions[]={"VK_KHR_surface","VK_EXT_metal_surface"};
inline constexpr const char* headless_extensions[]={"VK_KHR_surface","VK_EXT_headless_surface"};
inline constexpr std::span<const char* const> required_extensions(Backend b) noexcept {switch(b){case Backend::win32:return win_extensions;case Backend::xcb:return xcb_extensions;case Backend::wayland:return wayland_extensions;case Backend::android:return android_extensions;case Backend::cocoa:case Backend::uikit:return metal_extensions;case Backend::headless:return headless_extensions;default:return {};}}
// Cold WSI surface creation is implemented in the static library; native OS
// headers are private. Enable UWF_VULKAN to build this function.
[[nodiscard]] Result<VkSurfaceKHR> create_surface(NativeHandle h,VkInstance instance,PFN_vkGetInstanceProcAddr get,const VkAllocationCallbacks* alloc=nullptr) noexcept;
}
