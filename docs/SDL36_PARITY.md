# SDL 3.6 window / peripheral parity tracker (tpl 0.18.0)

This is a development release based on tpl 0.17.0. The version number is not a claim that all items from the earlier 0.10–0.16 roadmap have been implemented. SDL's public development branch currently identifies itself as 3.5.0 and is being developed toward 3.6. Compare against the published API, not unimplemented milestone proposals. Renderer, audio, camera capture, filesystem, networking and other unrelated subsystems are outside this project's scope. The comparison is by observable capability, not by whether tpl uses the same native implementation or exposes identical C functions.

## 0.18.0 additions and remaining limits

| Capability | New implementation | Remaining gap |
|---|---|---|
| Multi-format clipboard | XCB, Win32, Cocoa eager offers | X11 INCR, target inventory, lazy callbacks, Wayland/mobile, standard Windows HTML and other native formats; Windows/Cocoa not tested |
| Relative mouse mode | XCB and Win32 foreground raw input; release on focus loss/hide/destroy | No automatic focus re-acquisition or native queue flush; confinement rectangles and other backends not complete; Win32 untested |
| Global mouse query and warp | XCB, Win32, Cocoa | Wayland/mobile restrictions; core X11 only 3 buttons; Windows/Cocoa untested |
| Virtual joystick | Application-local source opened through Joystick, axes/buttons/hats/events | Not in common hardware inventory or Gamepads; no virtual sensors/touchpads/ball/haptic callbacks yet |
| Runtime mapping | Prepared gamepad semantic button/axis index mappings | No mapping database/import, automatic device-specific interpretation, full native integration or nonstandard semantic combinations |
| Metal | Borrowed layer accessor, explicit GraphicsApi::metal | No separate Metal view lifecycle or Apple SDK verification |

The 0.17.0 implementation table below is historical. The scope remains only the documented SDL window, monitor and peripheral API, plus graphics integration without a renderer. Existing tpl-only additions remain intact.

## Functionality added in 0.17.0

| Capability | Win32 | XCB | Cocoa | Wayland / mobile |
|---|---|---|---|---|
| Aspect ratio limits | WM_SIZING implementation (untested) | ICCCM min/max hints, tested | Fixed ratio code, untested; ranges unsupported | Unsupported |
| Transient window owner | Native owner handle, untested | WM_TRANSIENT_FOR, tested | Native child relationship, untested | Unsupported |
| Modal window request | Unsupported | EWMH request sent; actual modality requires a WM | Unsupported | Unsupported |
| Keyboard grab | Unsupported | XCB grab, tested | Unsupported | Unsupported |
| Window alpha-mask shape | Native region, untested | SHAPE bounding region, tested | Unsupported | Unsupported |
| Custom hit testing | WM_NCHITTEST callback, untested | Unsupported | Unsupported | Unsupported |
| Display screensaver inhibition | SetThreadExecutionState, untested | MIT-SCREEN-SAVER, tested | Unsupported | Unsupported |
| Safe area | Full desktop client | Full desktop client | NSView safe area, untested | Desktop Wayland full client; mobile unsupported |
| Binary clipboard | Unsupported (text path retained) | Single MIME, tested across two clients | Single native pasteboard type, untested | Unsupported |
| ICC profile data | GDI profile file, untested | Single output / _ICC_PROFILE property, tested transport | NSColorSpace data, untested | Unsupported |
| Raw per-device mouse/keyboard | Existing Raw Input plus opt-in native-64-bit batch, untested | XI 2.1 relative X/Y, buttons and keys, tested with XTest | Unsupported | Existing backend limitations |
| Display changes | Existing Win32 display events | RandR event subscription added; physical hotplug not tested | Existing backend limitations | Existing backend limitations |

No new third-party runtime dependency. X11 protocol headers are optional build-time prerequisites for SHAPE, RandR and XI2. The XInput2 wire client does not link libXi. Desktop APIs remain owner-thread operations and return typed Status/Result. No automatic logging, assertions, polling threads or graphics renderer added.

## Remaining gaps versus SDL 3.6's documented API

- Video: full parent/child and popup/tooltip creation semantics, modal lifecycle on every platform, complete relative mouse mode and confinement rectangles, reliable exclusive fullscreen with restoration, window property/state and synchronization coverage, all window events and mobile safe areas, Wayland decorations and protocol coverage. The new aspect/shape/hit-test/keyboard-grab APIs are not implemented across all backends.
- Display: complete per-display ICC on multi-monitor X11, HDR and display color events/metadata across supported platforms, full mode and DPI handling, reliable display hotplug everywhere. Advanced VRR/FreeSync/G-Sync tuning, DDC/CI, custom native caption colors and similar extras are **not** counted as mandatory SDL API parity.
- Keyboard/mouse: layout-dependent keycodes, robust text input lifecycle, editing/composition, IME candidates and text-input positioning across backends, system-wide mouse position on unsupported backends, complete relative mouse mode, cursor and grab support across Wayland/mobile; XInput2 raw source IDs are distinct from evdev device IDs. Raw XI2 supports labelled relative X/Y, not arbitrary absolute pointer axes; raw scroll is still delivered through normal scroll events.
- Joystick/gamepad: comprehensive native adapters and hotplug, standardized button/axis mapping for actual devices, runtime mapping database/import and native integration, virtual joystick inventory and full virtual capabilities, sensors, power/battery, touchpads, LEDs, rumble and trigger rumble, full button/axis/hat support. GameInput/DirectInput may help on Windows but use of those particular native APIs is not itself a public SDL parity requirement.
- Haptic/HID: full cross-platform force-feedback capability, device reports and feature reports, enumeration and vendor-specific support. HID descriptors cannot describe every proprietary protocol or semantic controller mapping.
- Touch/pen/sensor: complete touch and pen events including pressure, eraser and auxiliary buttons; physical sensor access and mobile integration.
- Clipboard/drag-and-drop: multi-MIME offers, lazy callbacks, clipboard update events, X11 INCR large transfers, standard native clipboard formats on Windows, text and file drop across backends and source-side support where provided by SDL. Eager multi-format offers are available on XCB, Win32 and Cocoa. XCB transfers are still limited by the server maximum request size; no INCR or lazy providers.
- System: native tray/menu API, message-box and file-dialog coverage, power and lifecycle events, mobile host integration. SDL exposes no general cross-platform global shortcut registration API in the comparison scope, so that is not a mandatory gap.
- Graphics integration (not rendering): full Vulkan loader/surface parity, OpenGL/ES context options, Metal view/layer API, iOS OpenGL ES if supported by platform. DX12 helpers are a tpl extra; keep existing module. No need to add a DirectX renderer.

## Usage notes

`aspect_limits(w, {{16,9},{16,9}})` requests a fixed ratio; `{}` removes the constraint. Size limits and native window manager restrictions still apply. The XCB modal operation submits a request, not proof that the compositor enforces it. The Win32 sizing callback has not been tested with conflicting size/aspect limits.

`set_window_shape(w, ImageView{pixels,width,height})` requires an undecorated window and a mask matching the current client size. `std::nullopt` restores the default shape. Reapply the mask after resizing. A shape clips the native window; it does not draw the contents or implement alpha blending. `set_hit_test` is Win32-only and its callback must not re-enter/mutate Platform.

`set_clipboard_data(mime, bytes)` copies a single payload. `set_clipboard_formats()` offers several eager payloads simultaneously on supported platforms. `request_clipboard_data(mime)` starts XCB's asynchronous transfer. Pump events and retry `clipboard_data`; it returns `not_ready` until the transfer is complete. Empty output queries the byte count; insufficient output returns `buffer_too_small` with required bytes in `Status::native`. Cocoa uses the native pasteboard type, mapping PNG and UTF-8 text explicitly. Native interoperability for arbitrary MIME types is not universal.

Raw X11 data is opt-in via Config::raw_mouse / raw_keyboard. Raw events are selected from XI2 master devices and use the physical source ID where supplied. Forwarding is restricted to the currently focused tpl window, with native IDs local to the X server. Relative X/Y mapping is discovered from the device's XI2 valuator labels and cached; the first report from a new device can incur an X server round trip. Fractional movement is accumulated per axis. `RawSample::control` distinguishes packet, motion, button and key; `native_code` contains the native key/button code. No new hot-path work is required when raw input is disabled.

`Config::raw_batch=true` is an experimental Win32 option. For a single live foreground window in a native 64-bit build, read the current WM_INPUT packet normally and drain subsequent buffered packets using GetRawInputBuffer. The batch is bounded to avoid starving GUI processing, and uses temporary aligned stack storage. Other cases, including 32-bit/WOW64 and multiple windows, keep the ordinary per-message path. Batch mode can group raw packets ahead of pending legacy/window messages and is intentionally off by default until Windows validation. It assumes the GUI thread is owned by tpl and does not drain raw events registered by another toolkit.

## Reference API

- https://wiki.libsdl.org/SDL3/QuickReference
- https://wiki.libsdl.org/SDL3/SDL_WindowFlags
- https://wiki.libsdl.org/SDL3/SDL_SetWindowAspectRatio
- https://wiki.libsdl.org/SDL3/SDL_SetWindowModal
- https://wiki.libsdl.org/SDL3/SDL_SetWindowKeyboardGrab
- https://wiki.libsdl.org/SDL3/SDL_SetWindowHitTest
- https://wiki.libsdl.org/SDL3/SDL_SetWindowShape
- https://wiki.libsdl.org/SDL3/SDL_SetClipboardData
- https://wiki.libsdl.org/SDL3/SDL_GetWindowICCProfile
- https://github.com/libsdl-org/SDL/milestone/32
- https://learn.microsoft.com/en-us/windows/win32/inputdev/about-raw-input
- https://learn.microsoft.com/en-us/windows/desktop/api/winuser/nf-winuser-getrawinputbuffer
