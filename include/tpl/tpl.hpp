#pragma once
// Public portable convenience header. No native OS headers.
#include <tpl/platform.hpp>
#include <tpl/devices.hpp>
#include <tpl/device_watch.hpp>
#include <tpl/input_mapping.hpp>
#include <tpl/input_types.hpp>
#include <tpl/buttons.hpp>
#include <tpl/metal.hpp>
#include <tpl/cursor_animation.hpp>
#include <tpl/image_cursor_animation.hpp>
#if TPL_GAMEPAD
#include <tpl/gamepad.hpp>
#endif
#if TPL_HID
#include <tpl/hid.hpp>
#include <tpl/hid_report.hpp>
#endif
#if TPL_VULKAN
#include <tpl/vulkan.hpp>
#endif

#if TPL_OPENGL
#include <tpl/opengl.hpp>
#endif
#if TPL_DX12
#include <tpl/dx12.hpp>
#endif

#if TPL_JOYSTICK
#include <tpl/joystick.hpp>
#include <tpl/virtual_joystick.hpp>
#if TPL_GAMEPAD
#include <tpl/gamepad_mapping.hpp>
#endif
#endif
#if TPL_DIALOGS
#include <tpl/dialog.hpp>
#endif
#if TPL_HAPTICS
#include <tpl/haptics.hpp>
#endif
#if TPL_MONITOR_CONTROL
#include <tpl/monitor_control.hpp>
#endif
