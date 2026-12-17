#pragma once
// Public portable convenience header. No native OS headers.
#include <uwf/platform.hpp>
#include <uwf/pixels.hpp>
#include <uwf/devices.hpp>
#include <uwf/device_watch.hpp>
#include <uwf/input_mapping.hpp>
#include <uwf/input_types.hpp>
#include <uwf/buttons.hpp>
#include <uwf/metal.hpp>
#include <uwf/cursor_animation.hpp>
#include <uwf/image_cursor_animation.hpp>
#if UWF_GAMEPAD
#include <uwf/gamepad.hpp>
#endif
#if UWF_HID
#include <uwf/hid.hpp>
#include <uwf/hid_report.hpp>
#endif
#if UWF_VULKAN
#include <uwf/vulkan.hpp>
#endif

#if UWF_OPENGL
#include <uwf/opengl.hpp>
#endif
#if UWF_DX12
#include <uwf/dx12.hpp>
#endif

#if UWF_JOYSTICK
#include <uwf/joystick.hpp>
#include <uwf/virtual_joystick.hpp>
#include <uwf/virtual_registry.hpp>
#if UWF_GAMEPAD
#include <uwf/gamepad_mapping.hpp>
#include <uwf/virtual_gamepads.hpp>
#endif
#endif
#if UWF_DIALOGS
#include <uwf/dialog.hpp>
#endif
#if UWF_HAPTICS
#include <uwf/haptics.hpp>
#endif
#if UWF_MONITOR_CONTROL
#include <uwf/monitor_control.hpp>
#endif
