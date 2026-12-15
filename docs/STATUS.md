# Status 0.3.0

Legend: tested = Linux build/run here; source = implementation written but not compiled on platform; partial = only named functionality; missing = no implementation. No platform has SDL3 parity.

| Backend | Implementation | Verification |
|---|---|---|
| Headless | Core, event pipeline and synthetic state | Linux x86-64 tested |
| Win32 | Window basics, relative raw mouse, native wait, position, raise, minimize/maximize/restore, borders, resize style, topmost, opacity, borderless fullscreen | Source only, no Windows or MinGW compiler here |
| XCB | Window basics, position/raise, EWMH maximize/fullscreen/topmost, minimize, opacity requests | Core/basic window/move/raise tested in Xvfb; no compositor/WM verification |
| Wayland | xdg-shell toplevel, configure/ack, close, title, size constraints, maximize/minimize/fullscreen requests, Vulkan handle | Source only, no Wayland development headers/scanner/compositor here |
| Cocoa | NSWindow, basic mouse/key events, resize, close, position, state operations, CAMetalLayer | Source only, no Xcode here |
| Android | Host-managed ANativeWindow attach/detach and event forwarding | Source only, no Android NDK/device here |
| UIKit | Host-managed CAMetalLayer attach/detach and event forwarding | Source only, no Xcode/device here |

## Window parity checklist (based on SDL3 CategoryVideo and related subsystems)

| Feature family | Coverage |
|---|---|
| Create/destroy/title/show/resize/multiwindow | Desktop basics except Wayland show/resize unsupported and initial hidden unsupported; mobile one logical window |
| Move, raise, minimize/maximize/restore | Desktop partial; Wayland move/raise restricted; XCB compositor confirmation missing |
| Borderless fullscreen | Win32 source; XCB/Wayland requests, Cocoa system fullscreen; no exclusive display-mode fullscreen |
| Border/resizable/topmost/opacity | Partial; see backend table |
| Logical/pixel dimensions, DPI | Partial pixel size events; no full DPI awareness, scale events or safe area API |
| Monitors and display modes, HDR, VRR, display hotplug | Missing |
| Window minimum/maximum size, aspect ratios, parent/modal/tooltip/popup | Missing except creation-time fixed size hints on XCB/Wayland |
| Window icons, attention, occlusion, shape, hit testing, capture, native menus/tray | Missing |
| Keyboard layout, scancodes, Unicode, full IME | Partial native key codes, Win32 UTF-16 units only |
| Mouse and raw input | Partial Win32, XCB, Cocoa; no Wayland input |
| Native cursors, animation, relative mode, confinement | Missing except compile-time animation scheduler |
| Clipboard, drag/drop, dialogs | Missing |
| Touch, pen, gestures | Missing |
| Gamepads, joysticks, HID, haptics, sensors | Missing |
| Mobile safe areas, lifecycle, orientation, automatic input | Host attach/detach only; missing full lifecycle integration |
| Vulkan WSI | All named backend adapter branches provided, not compiled here (no Vulkan SDK) |
| Error API | Typed values, no last-error storage; optional async handler, combined update; Linux regression tested |
| Threading | Owner plus post/snapshot; no full automatic dispatch, dedicated UI thread, synchronous cross-thread calls, or native wakeup |
| Memory/reflection/AutoVec | Inline-growing buffers, no manual SIMD, C++23 subset; no P2996, no allocator injection or allocation benchmark |
| Runtime fixes | Native Windows wait and static runtime link options; not yet verified on actual PE binary |

Architecture target x86/x64/ARM32/ARM64/RV32/RV64 remains aspirational where toolchains and OS support them; only x86-64 Linux tested. Apple/Android SDKs may require recent libc++ and deployment targets. Vulkan support is independent of CPU portability. Current Linux selects either XCB or Wayland at configure time. No claim of support for every SDL function, every platform or complete hardware compatibility. No comparative performance benchmark in this release.

Reference API inventory: https://wiki.libsdl.org/SDL3/CategoryVideo ; https://wiki.libsdl.org/SDL3/README-android ; https://wiki.libsdl.org/SDL3/README-ios ; https://developer.android.com/ndk/reference/group/native-window ; https://docs.vulkan.org/spec/latest/chapters/VK_KHR_surface/wsi.html .
