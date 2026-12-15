#pragma once
// Public portable convenience header. No native OS headers.
#include <tpl/platform.hpp>
#include <tpl/devices.hpp>
#include <tpl/input_mapping.hpp>
#include <tpl/cursor_animation.hpp>
#include <tpl/image_cursor_animation.hpp>
#if TPL_GAMEPAD
#include <tpl/gamepad.hpp>
#endif
#if TPL_HID
#include <tpl/hid.hpp>
#endif
#if TPL_VULKAN
#include <tpl/vulkan.hpp>
#endif
