# Status 0.8.1

Extended semantic buttons and optional raw-state tracking. The standard fast keyboard state has 284 code slots, no imposed 512-code limit on raw events; the separate sparse tracker accepts arbitrary uint32_t button IDs with growth. `MouseButton` has named indices 0..31, `PadButton` has 30 semantic flags (two reserved XInput mask bits); these are fast caches, not a limit on raw reports. XCB and Cocoa preserve native button IDs; Wayland no longer drops unrecognized mouse buttons in its listener. Key translation is expanded for evdev/Win32; many named HID usages do not have a native mapping on every backend. Linux gamepad mapping adds C/Z, guide and digital trigger buttons. Windows XInput still exposes only its standard controls. `Gamepads::raw_buttons` queries Linux evdev capabilities/state and XInput standard flags; Apple and provider raw queries are unsupported. Joystick raw buttons remain Linux-only. No complete GameInput or arbitrary HID report decoding, controller mapping database, full mobile input or SDL3 feature parity. Device names remain sourced from native APIs. All native implementations except XCB are unverified on target OSes; Linux physical device tests were unavailable. Recompile API consumers after layout changes. Prior display/graphics capabilities retained.

# Status 0.8.0

New advanced display/input features (implementation, not a hardware certification):

| Feature | Win32 | XCB | Wayland | macOS | iOS / Android |
|---|---|---|---|---|---|
| Display capabilities | DXGI / DisplayConfig source | RandR query tested, EDID parser synthetic tests | output rotation source | NSScreen EDR / CG source | unsupported |
| HDR capability | newer DisplayConfig or active PQ | CTA EDID if exposed | unknown | EDR headroom | unknown |
| HDR active | DXGI / DisplayConfig source | unknown | unknown | not inferred from EDR | unknown |
| HDR OS toggle | newer HDR-specific Windows API source | unsupported | unsupported | unsupported | unsupported |
| VRR capability | unknown; DXGI tearing queried separately | optional driver property, not hardware-tested | unknown | unknown | unknown |
| VRR active / range | unknown | unknown | unknown | unknown | unknown |
| Display mode switch | source, temporary desktop change | current mode no-op tested; constrained CRTC mode switch source | unsupported | source | unsupported |
| Window display / centering | source | Xvfb tested, no WM | unsupported | source | unsupported |
| DX12 color space and tearing | source | unsupported | unsupported | unsupported | unsupported |

New portable semantic enums and typed accessors/mapping helpers are compiled and tested. They do not imply complete native mapping, new sensor drivers, haptic effects or gesture recognition. Mode flags/native IDs are transient; optional data is intentionally unknown when not reported. No automatic HDR or desktop-mode changes. EDID static metadata is not a measurement of current output luminance; actual rendering remains caller-owned. Prior major gaps remain, including per-monitor VRR on Windows, Wayland color-management/presentation protocols, mobile display integration, actual hardware mode switching, full GameInput/controller mapping/haptics, tray, clipboard, and IME. No full SDL3 feature parity.

Sources: Microsoft DXGI_OUTPUT_DESC1 and Variable refresh rate displays documentation, MinGW wingdi.h commit e33940a2, Apple NSScreen EDR documentation, Linux DRM/KMS documentation. See README for API semantics.

# Status 0.7.0

Development release, not SDL3 feature parity. 0.7.0 adds optional OpenGL and DX12 adapters, native device name sources, X11 RandR monitor/mode enumeration, Linux raw joystick API, Win32 per-device raw input and IME preedit callbacks, mobile device inventory adapters and Windows/macOS native dialogs. Only Linux XCB/headless and XCB EGL have been compiled and exercised here; other new paths remain source-only. The Android inventory requires an explicit JNI environment.

 Version 0.6.5 adds native per-window appearance API and Win32 stable-frame resize policy. Win32 uses DWM and native command/hit-test filtering (no custom decoration rendering); Cocoa uses NSAppearance. Windows and macOS changes are source-only and not yet verified by a native compiler or desktop. The previous Wayland decoration limitation remains. Version 0.6.4 replaces the experimental Win32 resize lock with native styles, preserves client geometry on ordinary frame changes, removes demo startup icon and size constraints, and requests Wayland compositor decorations via optional xdg-decoration. No client-side decoration fallback is provided. Win32 and Wayland source changes remain unverified on their native platforms. X11 and Cocoa already use native window-manager/AppKit decorations; mobile windows remain host-owned. Version 0.6.2 moves native device inventory into the public library API and isolates native Vulkan WSI headers in its implementation. It does not claim new window/input backend coverage. Linux x86-64/GCC 14.2 core and XCB are tested; Windows, Wayland, Apple and Android source paths and physical peripherals remain unverified. C++26 mode builds locally using the supported C++23 subset. Full GCC 16 reflection, additional CPU architectures and actual Vulkan WSI are unverified. Unsupported operations return a typed error, not success.

| Feature | Win32 | XCB | Wayland | macOS | iOS | Android |
|---|---|---|---|---|---|---|
| Native theme selection | DWM source | system WM only | system compositor only | NSAppearance source | host | host |
| Caption/text/border color, corners, backdrop | Windows 11 source, OS-dependent | unsupported | unsupported | unsupported | host | host |
| Resize lock / maximize/minimize permission | stable frame source | native resize hints only | native resize hints only | native AppKit source | host | host |
| Window creation/basic operations | source | tested basics | partial source | source | host attach | host attach |
| Position, size, fullscreen, minimize/maximize | source | tested basics/EWMH | restricted source | source | host | host |
| Idle/wake from posted commands | source | tested | source | source | host | host |
| Window icon | color source | property tested | missing | application icon | app bundle | app resources |
| System/custom/animated cursor | source | system/mono helper tested | missing | partial source | missing | missing |
| Attention / flash | source | EWMH request tested, WM behavior unverified | missing | Dock request, no cancel | missing | missing |
| Taskbar progress | COM source | missing | missing | missing | missing | missing |
| Size constraints | source | property tested | source | source | host | host |
| Mouse capture/warp/confine | source | capture/warp/grab source, warp tested | missing | missing | missing | missing |
| Mouse passthrough/focus | source | focus source | restricted | source | host | host |
| Keyboard physical codes | expanded subset | expanded subset tested | expanded subset source | expanded subset source | host | NDK subset source |
| Mouse clicks and position | source | tested | basic seat source | source | host | NDK subset source |
| Raw relative mouse | relative events and optional per-device callback source (not buffered Raw Input) | missing | missing | missing | missing | missing |
| Gamepads | XInput source | evdev cached samples source | evdev cached samples source | GameController source | GameController source | NDK + provider |
| Gamepad rumble | XInput source | evdev FF source | evdev FF source | missing | missing | provider |
| Device inventory (keyboard/mouse/etc.) | Raw Input + HID/PnP names source | Linux API tested (empty inventory) | same Linux implementation | IOHID source | GameController source | explicit JNI adapter source |
| Raw HID and metadata | source | Linux enumeration/errors tested, report descriptor source | same Linux implementation | enumeration/output/feature/metadata source | missing | missing |
| Touch and pen | WM_POINTER source, pressure/tilt | missing | basic multi-touch source | missing | host events | touch/stylus pressure helper |
| OpenGL context / presentation | WGL source | EGL 4.5 core tested | EGL source | NSOpenGLContext source | unsupported | EGL ES source (host window) |
| Direct3D 12 swapchain | DXGI source | unsupported | unsupported | unsupported | unsupported | unsupported |
| Raw joystick API | unsupported | evdev source | evdev source | unsupported | unsupported | unsupported |
| Explicit message / file dialogs | source | unsupported | unsupported | source | unsupported | unsupported |
| Vulkan WSI | source | source | source | Metal surface source | host layer source | native surface source |
| Monitor enumeration | native monitor source | RandR output tested on Xvfb; physical hardware unverified | wl_output source | NSScreen source | host | host |
| Display modes | enumerate source | RandR mode tested | enumerate source | enumerate source | host | host |
| Native window geometry | source | tested | restricted/missing | source | host | host |
| Clipboard text | native UTF-8 source | normal UTF8_STRING selection tested | missing | NSPasteboard source | missing | missing |
| Drag & Drop | shell file drop source only | missing | missing | missing | host | host |
| Unicode/IME/layouts | Unicode scalar + IME preedit source, partial | missing | missing | basic scalar source, IME missing | host | host |
| HDR/VRR, exclusive modes, window shapes, hit test, modal, safe area, popup, dialogs, tray | missing/partial | missing/partial | missing | missing/partial | missing | missing |

## Performance and constraints

- `update` remains nonblocking. Threaded `post` only signals the OS if a waiter is armed. The single diagnostic example explicitly samples gamepads; press P to disable sampling for event-only idle. Wake pipe/handle is allocated at init in threaded configurations; no new per-frame allocation. Optional caller clock skip, text input and native tuning. Snapshot publication remains optional (not safe to read owner data concurrently without external synchronization).
- Linux XCB mode and native Wayland are separate build choices. XCB clipboard ordinary UTF-8 transfers only (no INCR or persistence); XCB screen enumeration is not RandR. Wayland wl_output and touch added but no fractional scaling, relative pointer, cursor, selection or text-input protocols, output modes may be incomplete, and work area is unavailable. Some platform features are restricted by compositor/OS policy.
- Win32 file drops are not general drag-and-drop; passthrough uses layered styles, may impact WSI. Cursor confinement depends on focused window; high DPI depends on application's awareness. Native mouse raw input remains per-message, not batched. Only standard XInput gamepads, not full GameInput. Apple source has no full IME/GC haptics/HID asynchronous input.
- iOS/Android require host UI, lifecycle, permission and input forwarding; not complete native app templates. No mobile HID bridge. No confirmed working Vulkan surface on any platform in this environment.
- Native reflection only generates enum metadata; no general reflection-driven backend generation. No hand-coded SIMD. C++23 fallback on Apple/Android. No claim that every operation is inlined or faster than SDL3. API is not universally thread-safe: owner-thread methods plus explicit post for supported commands.
- Remaining major work: native Wayland/X11 cursor/input/IME protocols, multi-monitor/modes and HDR/VRR, general clipboard/drop/dialogs/tray, full joystick/haptics/HID/sensor support and mobile integration; test on actual systems and hardware. Compare equivalent features with SDL3.

Reference API inventory: https://wiki.libsdl.org/SDL3/CategoryVideo ; https://wiki.libsdl.org/SDL3/CategoryMouse ; https://wiki.libsdl.org/SDL3/CategoryClipboard ; https://wiki.libsdl.org/SDL3/CategoryGamepad ; https://wiki.libsdl.org/SDL3/CategoryHIDAPI ; https://wayland.freedesktop.org/docs/html/apb.html ; https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-msgwaitformultipleobjectsex .

## Remaining priority gaps

- Full GameInput and gamepad mappings, controller sensors, haptics, and physical-device validation.
- Raw Input batching, per-device input across other operating systems, full IME/layout/text handling and accessibility.
- HDR/VRR, exclusive display modes, RandR hotplug, complete Wayland input/window/clipboard protocols and decoration fallback.
- Arbitrary-format clipboard/drag and drop, tray, Linux/mobile dialogs, window shapes and advanced window management.
- Full mobile lifecycle and input integration, iOS OpenGL ES, and hardware/platform testing.
- Real SDL3 performance comparison, memory and power measurements, Vulkan WSI validation and full C++26 reflection/architecture builds.
