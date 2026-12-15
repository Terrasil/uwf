#include <tpl/vulkan.hpp>
#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <vulkan/vulkan_win32.h>
#elif defined(TPL_HAS_XCB)
#include <xcb/xcb.h>
#include <vulkan/vulkan_xcb.h>
#elif defined(TPL_HAS_WAYLAND)
#include <wayland-client.h>
#include <vulkan/vulkan_wayland.h>
#elif defined(__ANDROID__)
#include <android/native_window.h>
#include <vulkan/vulkan_android.h>
#elif defined(__APPLE__)
#include <vulkan/vulkan_metal.h>
#endif
namespace tpl::vulkan {
Result<VkSurfaceKHR> create_surface(NativeHandle h,VkInstance instance,PFN_vkGetInstanceProcAddr get,const VkAllocationCallbacks* alloc) noexcept {
    if(!get||!instance)return std::unexpected(Status{Error::invalid_argument});
    VkSurfaceKHR surface=VK_NULL_HANDLE; VkResult r=VK_ERROR_EXTENSION_NOT_PRESENT;
    switch(h.backend){
#if defined(_WIN32)
    case Backend::win32:{if(!h.window||!h.connection)return std::unexpected(Status{Error::invalid_argument});auto f=reinterpret_cast<PFN_vkCreateWin32SurfaceKHR>(get(instance,"vkCreateWin32SurfaceKHR"));if(!f)break;VkWin32SurfaceCreateInfoKHR ci{};ci.sType=VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR;ci.hinstance=static_cast<HINSTANCE>(h.connection);ci.hwnd=reinterpret_cast<HWND>(h.window);r=f(instance,&ci,alloc,&surface);break;}
#elif defined(TPL_HAS_XCB)
    case Backend::xcb:{if(!h.window||!h.connection)return std::unexpected(Status{Error::invalid_argument});auto f=reinterpret_cast<PFN_vkCreateXcbSurfaceKHR>(get(instance,"vkCreateXcbSurfaceKHR"));if(!f)break;VkXcbSurfaceCreateInfoKHR ci{};ci.sType=VK_STRUCTURE_TYPE_XCB_SURFACE_CREATE_INFO_KHR;ci.connection=static_cast<xcb_connection_t*>(h.connection);ci.window=static_cast<xcb_window_t>(h.window);r=f(instance,&ci,alloc,&surface);break;}
#elif defined(TPL_HAS_WAYLAND)
    case Backend::wayland:{if(!h.window||!h.connection)return std::unexpected(Status{Error::invalid_argument});auto f=reinterpret_cast<PFN_vkCreateWaylandSurfaceKHR>(get(instance,"vkCreateWaylandSurfaceKHR"));if(!f)break;VkWaylandSurfaceCreateInfoKHR ci{};ci.sType=VK_STRUCTURE_TYPE_WAYLAND_SURFACE_CREATE_INFO_KHR;ci.display=static_cast<wl_display*>(h.connection);ci.surface=reinterpret_cast<wl_surface*>(h.window);r=f(instance,&ci,alloc,&surface);break;}
#elif defined(__ANDROID__)
    case Backend::android:{if(!h.window)return std::unexpected(Status{Error::invalid_argument});auto f=reinterpret_cast<PFN_vkCreateAndroidSurfaceKHR>(get(instance,"vkCreateAndroidSurfaceKHR"));if(!f)break;VkAndroidSurfaceCreateInfoKHR ci{};ci.sType=VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR;ci.window=reinterpret_cast<ANativeWindow*>(h.window);r=f(instance,&ci,alloc,&surface);break;}
#elif defined(__APPLE__)
    case Backend::cocoa:case Backend::uikit:{if(!h.window)return std::unexpected(Status{Error::invalid_argument});auto f=reinterpret_cast<PFN_vkCreateMetalSurfaceEXT>(get(instance,"vkCreateMetalSurfaceEXT"));if(!f)break;VkMetalSurfaceCreateInfoEXT ci{};ci.sType=VK_STRUCTURE_TYPE_METAL_SURFACE_CREATE_INFO_EXT;ci.pLayer=reinterpret_cast<const CAMetalLayer*>(h.window);r=f(instance,&ci,alloc,&surface);break;}
#endif
    case Backend::headless:{auto f=reinterpret_cast<PFN_vkCreateHeadlessSurfaceEXT>(get(instance,"vkCreateHeadlessSurfaceEXT"));if(!f)break;VkHeadlessSurfaceCreateInfoEXT ci{};ci.sType=VK_STRUCTURE_TYPE_HEADLESS_SURFACE_CREATE_INFO_EXT;r=f(instance,&ci,alloc,&surface);break;}
    default:return std::unexpected(Status{Error::unsupported});}
    if(r!=VK_SUCCESS)return std::unexpected(Status{Error::native_failure,r});return surface;
}
}
