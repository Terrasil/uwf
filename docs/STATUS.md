# Status 0.20.0 (UWF)

| Feature | Availability |
|---|---|
| Event-driven semantic gamepad cache | Linux evdev; synthetic decoder verified, physical device unverified |
| Ball, touchpad, sensor and power API | Application-owned virtual joysticks only |
| Virtual gamepad provider | Portable, explicit adapter, not OS-wide virtual hardware |
| Native device discovery, windows, monitors and graphics | Existing backend coverage retained |

No automatic native accelerometer, gyroscope, touchpad or battery driver was
added. The Linux cache uses standard kernel semantic controls, not a model
database; arbitrary controls remain available through raw joystick/HID APIs.

# Status 0.19.0 (UWF)

Public API, build and ABI use the UWF namespace and naming. Existing backends and optional modules retained. New portable features and optimizations are described in README and PERFORMANCE. Native Win32 roles/modal lifecycle and cross-desktop clipboard inventory are source implementations, not verified native functionality in this environment. No claim of complete SDL 3.6 parity. No new required runtime dependencies or background threads.

| New feature | Scope |
|---|---|
| Role windows / modality | Win32 source; tests/win32_roles.cpp for a real desktop |
| Per-window text delivery | Common state and Win32/Cocoa gates; headless test |
| Clipboard inventory | Win32/XCB/Cocoa source; independent-client XCB regression test added |
| Virtual device registry | Application-local, generation checks, dynamic registration, mapped reads |
| Output callbacks / hats / names | Virtual device; Linux evdev standard hats and names source built |
| Bulk HID, pixel conversion, EDID, buffer and mapping improvements | Tests and benchmark evidence in PERFORMANCE |

Historical records follow.

# Status 0.18.0

Development release extending 0.17.0; **not full SDL 3.6 parity**. No new external dependency. Linux/XCB and headless were built and tested; Windows, Cocoa, mobile and Wayland remain unverified.

| Feature | Implementation | Verification |
|---|---|---|
| Virtual joystick source | Native-independent, shared Joystick read interface; dynamic controls, optional queued events | Synthetic tests incl. 2048 buttons, axes, hats, partial queue reads, detach |
| Prepared runtime gamepad mappings | Semantic binding resolution once; validated direct-index reads | Synthetic tests incl. inverted axes, trigger ranges, large raw button index, invalid mappings |
| Multi-format clipboard | XCB, Win32, Cocoa | XCB tested two independent clients; Windows/Cocoa source-only |
| Relative mouse mode | XCB, Win32, raw_mouse required | X11 XTest dx=7/dy=9, focus-loss/hide/destroy; Win32 source-only |
| Global pointer query/warp | XCB, Win32, Cocoa | XCB tested, Win32/Cocoa source-only |
| Metal layer accessor | Existing Cocoa CAMetalLayer or UIKit host-supplied layer | Unsupported-path test on headless; Apple source-only |
| Unified demo | A, I, F23 and Backspace extensions | Builds on Linux, native feature tests separately |

No new mandatory per-frame polling or worker thread. Virtual device reads are not OS-wide enumeration; relative mode releases on focus loss and does not automatically re-engage. No automatic mapping database, full clipboard target listing/INCR/lazy provider, full Metal lifecycle, or new mobile/Wayland backend implementation. Historical release status follows.

# Status 0.17.0

Consolidated development release, **not complete SDL 3.6 parity**. Prior status sections below are historical. The new native X11 features and raw input have been tested under Xvfb; Windows, Cocoa, Wayland and mobile changes are unverified on their target SDKs.

# Status 0.9.0

| Feature | Implementation | Verification |
|---|---|---|
| HID descriptor layout/bit codec | Portable C++, signed and nonaligned 1–32-bit scalar fields, input/output/feature, range usages, report IDs | Synthetic tests and sanitizers passed |
| HID decoder for Win32 | HidP preparsed controls and cached scratch, data indices | Source only, no Windows SDK/compiler |
| Force feedback | Linux evdev effects, gain, autocenter, explicit lifetime | Build/error paths; no physical force-feedback device |
| Monitor brightness/contrast | Win32 native DDC/CI, physical monitor selection | Source only; no physical monitor test |
| Hotplug watch | Linux inotify device-node notifications, caller-owned wait | Open/nonblocking wait/close tested; no real plug/unplug |
| X11 mouse passthrough | SHAPE 1.1 direct XCB protocol, restore default shape | Enable/disable request passed on Xvfb; compositor/WM decorations not tested |
| Example | Existing unified example with F15–F19 feature inspection | Compiled on Linux |

No new third-party dependencies. Win32 uses the native dxva2 system library. Existing native backend/SDK dependencies remain. `Platform::update()` and common input hot paths unchanged. New modules are independent and explicitly invoked. HID parser does not expose all collection/unit information or alternate usage sets; scalar codec handles up to 32 bits per field. Win32 HidP decoder does not handle value arrays. Linux device watcher is separate from the platform wait mechanism, and physical device presence/identity still requires enumeration. No model-name or button-model database added. New hardware effects and monitor controls must be tested on real hardware. Windows, Wayland, Cocoa, iOS and Android remain unverified, and full SDL3 parity is still missing (including GameInput, buffered Raw Input, full IME, advanced VRR, tray, arbitrary clipboard/drag-and-drop formats, mobile integration and full mapping coverage). Existing capabilities from 0.8.1 retained.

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
