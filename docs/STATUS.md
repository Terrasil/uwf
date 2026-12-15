# Status 0.5.1

Development release. Not SDL3 feature parity. Only Linux x86-64 (GCC 14.2) core and XCB tested in this environment. Source on other platforms is unverified. No physical peripheral tests. `unsupported` is returned instead of pretending an absent native operation succeeded. Headless explicitly simulates selected operations.

| Feature | Win32 | XCB | Wayland | macOS | iOS | Android |
|---|---|---|---|---|---|---|
| Window creation/basic operations | source | tested basics | source partial | source | host attach | host attach |
| Position, size, fullscreen, minimize/maximize | source | tested basics/EWMH requests | restricted source | source | host | host |
| Window icon | color source | property tested | missing | application icon source | app bundle | app resources |
| System cursor | source | tested | missing | subset source | missing | missing |
| Custom cursor | color source | monochrome tested | missing | color source | missing | missing |
| Cursor animation | caller-driven source | tested helper, mono | missing | caller-driven source | missing | missing |
| Attention / flash | native source | EWMH request tested, WM behavior unverified | missing | Dock request source, cancel missing | missing | missing |
| Taskbar progress | COM source | missing | missing | missing | missing | missing |
| Size constraints | source | tested property | source | source | host | host |
| Mouse capture / cursor warp | source | source / tested warp | missing | missing | missing | missing |
| Keyboard physical codes | common subset source | common subset tested | common subset source | common subset source | host | NDK subset source |
| Mouse clicks and position | source | tested core | basic seat source | source | host | NDK subset source |
| Raw relative mouse | Win32 relative events source | missing | missing | missing | missing | missing |
| Gamepads | XInput source | evdev Linux source, no hardware test | evdev Linux source | GameController source | GameController source | NDK translation + provider, host discovery |
| Gamepad rumble | XInput source | evdev FF source | evdev FF source | missing | missing | host provider |
| Raw HID | enumeration/I/O/feature source | enumeration/errors tested, hardware I/O unverified | same Linux implementation | enumeration/output/feature source | missing | missing |
| Touch and pen | missing | missing | missing | missing | host events | basic touch source, no pressure/tilt |
| Vulkan WSI | source | source | source | Metal surface source | host layer source | native surface source |
| Monitor enumeration, modes, HDR/VRR | missing | missing | missing | missing | missing | missing |
| Clipboard, drag and drop, dialogs, tray | missing | missing | missing | missing | missing | missing |
| Full IME, Unicode, keyboard layouts | partial UTF-16 | missing | missing | missing | host | host |
| Window shape, hit test, occlusion, modal, safe area, popup | missing | missing | missing | missing | missing | missing |

## Core and performance

Typed return values, no library error buffer, no implicit logging/popups. Optional async error callback. Owner-thread operations with explicit `post()` for supported commands; not all operations auto-dispatch. Compile-time switches for threading, snapshots, gamepad, HID and optional native reflection. Stack-first growing buffers. No hand-coded SIMD. Explicit cursor animation does not require work inside `Platform::update()`. Device enumeration and sampling are separate from window updates. Linux gamepad sampling currently uses kernel snapshot ioctls, so not yet an optimized event-driven gamepad path. No comparative SDL benchmark for 0.5.0. Reflection currently provides compile-time enum metadata only, not all proposed reflection-driven generation. C++23 fallback on Apple/Android; GCC 16 reflection not available for verification.

## Important constraints

Linux backend is selected at build time (XCB or Wayland), not runtime. XCB key conversion assumes conventional evdev-based XKB keycodes. Apple controller list indices can change on reconnect; packet is a change token. Linux device discovery depends on `/dev/input/event*` permissions and standard gamepad mappings; slots may remain after unplug and be reused. HID enumeration is separate from permission to open. No automatic HID input queue on macOS, no USB/Bluetooth host bridge on mobile. iOS and Android must be integrated into a native host application; not standalone mobile examples. Wayland input source binds one seat at protocol version 1; text, key repeat, advanced scroll, touch, cursor protocols and relative-pointer protocol are missing. XCB attention sends an EWMH request, not guaranteed taskbar animation. Vulkan headers, actual WSI creation, Windows, Wayland, Apple and Android compilation, other CPU architectures and physical device input are not verified here.

Reference API inventory: https://wiki.libsdl.org/SDL3/CategoryVideo ; https://wiki.libsdl.org/SDL3/CategoryMouse ; https://wiki.libsdl.org/SDL3/CategoryGamepad ; https://wiki.libsdl.org/SDL3/CategoryHIDAPI ; https://gcc.gnu.org/projects/cxx1y.html .
