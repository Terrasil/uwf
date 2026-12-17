# UWF (Universal Window Framework)

High-performance cross-platform C++ windowing, monitor and input framework with native graphics API integration. UWF is a static library designed for explicit resource ownership, low overhead, configurable functionality and direct access to operating-system facilities.

## Features

- Native windows, system decorations, themes, multiple windows, sizing and positioning.
- Keyboard, mouse, touch, pen, raw input, joysticks, gamepads and HID devices.
- Typed semantic input mappings with independent, caller-sized raw controls.
- Application-local virtual joysticks and gamepads, including touchpads, sensors, balls, power state and output callbacks.
- Display and video mode enumeration, HDR and VRR capability queries, ICC profiles and physical monitor controls where supported.
- Optional Vulkan, OpenGL, Direct3D 12 and native Metal integration.
- Clipboard, cursors, icons, attention requests, taskbar progress, file drops and native dialogs.
- Explicit event processing, optional cross-thread commands and snapshots, and event-driven idle waiting.
- No mandatory renderer, SDL or GLFW dependency; native OS APIs, system libraries and selected SDK headers are used.

## Integration

Requires CMake 3.25+ and a C++26-capable compiler, or C++23 with a suitable standard library. The portable core uses a C++23 subset; native C++26 reflection is optional.

```cmake
add_subdirectory(uwf)
target_link_libraries(my_app PRIVATE uwf::uwf)
```

```cpp
#include <uwf/uwf.hpp>

int main()
{
    uwf::Platform platform;
    if (!platform.init()) return 1;

    const auto window = platform.create({
        .title = "Example",
        .width = 1280,
        .height = 720
    });

    if (!window) {
        (void)platform.shutdown();
        return 1;
    }

    auto frame = platform.update(*window);
    while (frame && *frame) {
        // Process input and render here.
        frame = platform.update(*window);
    }

    // Destroy graphics resources before shutting down UWF.
    const auto shutdown = platform.shutdown();
    return frame && shutdown ? 0 : 1;
}
```

Use one `update()` per application frame for multiple windows, then query individual window states. The single-window overload returns `Result<bool>`: `true` while open, `false` on a close request or destruction, and a typed error on failure. `begin_frame()` and `poll()` provide separate control of event reset and processing.

## Platform support

| Platform | Window backend | Graphics integration |
| --- | --- | --- |
| Windows | Win32 | Vulkan, WGL OpenGL, Direct3D 12 |
| Linux | XCB or Wayland | Vulkan, EGL OpenGL |
| macOS | Cocoa | Vulkan via a compatible Metal-backed implementation, OpenGL, Metal layer |
| Android | Host-provided ANativeWindow | Vulkan, EGL OpenGL ES |
| iOS | Host-provided CAMetalLayer | Vulkan via a compatible Metal-backed implementation, Metal layer |
| Headless | Portable test backend | No native drawable |

Backend availability varies by feature. Mobile applications require a native host and explicit lifecycle/input integration; no app packaging is provided. Wayland is a separate build configuration, requires a presented buffer to show the window, and does not implement every desktop protocol. The macOS OpenGL path is limited by the system driver. Metal integration exposes a borrowed native layer, not a Metal renderer.

See [backend coverage](docs/STATUS.md) and [test results](docs/TEST_RESULTS.md) for precise support and validation limits. Source availability does not imply a verified native build or physical hardware support.

## Build

### Windows (MinGW)

Use a consistent MinGW distribution for the compiler, headers and linker. Static MinGW compiler runtime linking is enabled by default; OS DLLs remain dynamically linked.

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DUWF_CXX_STANDARD=26
cmake --build build
ctest --test-dir build --output-on-failure
.\build\uwf_example.exe
```

See [Windows runtime configuration](docs/WINDOWS_RUNTIME.md) if diagnosing DLL imports or toolchain incompatibilities.

### Linux

XCB is the default desktop backend. Install the native development packages, such as `libxcb1-dev`, `pkg-config` and `ninja-build` on Debian/Ubuntu. Vulkan and EGL development packages are needed only for the selected adapters. Wayland requires `libwayland-dev`, `wayland-protocols` and `wayland-scanner`.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

Select Wayland with `-DUWF_LINUX_BACKEND=WAYLAND`, or build without a desktop backend using `-DUWF_XCB=OFF` with the default XCB selection. Native XCB integration tests require a display server, for example `xvfb-run -a ./build/uwf_native_test`.

### Apple and Android

Use an SDK and standard library supporting `std::expected`. Apple and Android default to C++23 compatibility; C++26 is selectable when supported by the toolchain. macOS uses AppKit on the main thread. The Cocoa bridge is Objective-C++ without ARC.

Android builds use the NDK CMake toolchain; iOS builds use Xcode and the iOS SDK. The application owns the native host, surface and mobile event loop. See [mobile integration](docs/MOBILE.md).

## Configuration

Set CMake options before adding UWF as a subdirectory.

| Option | Default | Purpose |
| --- | --- | --- |
| `UWF_CXX_STANDARD` | 26 (23 on Apple/Android) | Language standard |
| `UWF_THREADING` | ON | Owner-thread checks, asynchronous commands and wakeups |
| `UWF_SNAPSHOTS` | Same as threading | Cross-thread window snapshot publication |
| `UWF_LTO` | ON | Release interprocedural optimization |
| `UWF_NATIVE_TUNING` | OFF | Compiler tuning for the build host |
| `UWF_NO_EXCEPTIONS` | ON | Disable exceptions and RTTI in GCC/Clang library builds |
| `UWF_GAMEPAD`, `UWF_JOYSTICK` | ON | Semantic and raw controller interfaces |
| `UWF_HID`, `UWF_HAPTICS` | ON | HID transport and force feedback |
| `UWF_DIALOGS`, `UWF_MONITOR_CONTROL` | ON | Native dialogs and physical monitor control |
| `UWF_VULKAN`, `UWF_OPENGL`, `UWF_DX12` | OFF | Optional graphics integration |
| `UWF_REFLECTION` | OFF | Native C++26 reflection; requires a supporting GCC 16+ compiler |
| `UWF_STATIC_MINGW_RUNTIME` | ON | Static compiler runtime on MinGW |
| `UWF_TESTS`, `UWF_BENCHMARKS`, `UWF_EXAMPLES` | ON | Development executables (disabled for mobile targets) |

## Window and desktop integration

### Native window appearance

The operating system draws native decorations rather than UWF rendering a custom title bar. Win32 uses standard system window styles; X11 delegates decoration to the window manager; Cocoa uses native NSWindow styles. Wayland requests server-side decoration when available.

```cpp
const auto w = platform.create({
    .title = "Example",
    .theme = uwf::Theme::system
});

if (w) {
    (void)platform.set_theme(*w, uwf::Theme::dark);
    (void)platform.set_resizable(*w, false);
    (void)platform.set_maximizable(*w, false);
    (void)platform.set_minimizable(*w, true);

    // Optional native appearance settings; inspect returned Status.
    (void)platform.set_caption_color(*w, uwf::Rgb{28, 36, 50});
    (void)platform.set_corner_style(*w, uwf::CornerStyle::rounded);
    (void)platform.set_backdrop(*w, uwf::Backdrop::mica);
    (void)platform.set_caption_color(*w); // Restore native default.
}
```

Windows uses native DWM attributes for supported themes, caption/text/border colors, corners and backdrops. Availability depends on OS version. Resize locking retains the native frame and filters resize and maximize interactions. Native appearance is subject to OS and compositor policy, including whether dark decoration is available. The Windows visual behavior requires target-system validation.

### Window management

Create, destroy, show, hide, resize, move, focus, minimize, maximize, restore, toggle fullscreen/borders/topmost, adjust opacity, constrain size/aspect ratio, set transient parent or modality, grab keyboard, set hit tests and window shapes, and inhibit the screensaver. Supported backends implement these using native mechanisms. Fullscreen does not create an exclusive graphics swapchain. Window-manager requests can be asynchronous.

Win32 also supports native popup and tooltip roles via `WindowDesc::role`, `parent` and client-relative coordinates; rendering and dismissal remain application responsibilities. Owned windows are cleaned up with their parent. Win32 owner-modal windows allow one modal child per immediate owner; nested ownership is possible. Hide or unset restores the owner; explicitly re-enable modality after showing again.

Other desktop features include system/custom cursors, `ImageCursorAnimation`, icons, attention flashing, taskbar progress, file drops, mouse capture and passthrough, keyboard and text controls. Custom images use straight-alpha numeric `0xAARRGGBB`; XCB cursors may use a monochrome fallback. Cursor animation is driven by caller-owned time and pixels. File drop paths and native callback views are transient.

### Clipboard and dialogs

- `set_clipboard` and `clipboard` handle UTF-8 text. An empty destination queries required bytes; no terminating NUL is appended.
- `set_clipboard_formats` publishes multiple eagerly copied MIME payloads; `clipboard_data` retrieves into caller-owned memory.
- `request_clipboard_formats` and `clipboard_formats` enumerate accessible supported MIME names on Win32, XCB and Cocoa.
- XCB requests text, MIME formats and binary data asynchronously. Continue pumping events until the requested data is ready. Clipboard ownership also requires event processing. One outstanding transfer is supported; INCR, lazy providers and arbitrary native-only formats are not.
- Windows uses standard text and registered native formats, with private length metadata for exact UWF binary payload sizes. External producers without this metadata may return allocation-sized data.
- `uwf::dialog` exposes explicitly invoked native file and message dialogs on supported Windows/macOS backends. UWF never shows automatic error dialogs.

## Displays and monitors

```cpp
const auto id = platform.window_display(window);
if (id) {
    const auto caps = platform.display_capabilities(*id);
    if (caps && caps->hdr_active == uwf::Support::yes) {
        // Select an appropriate supported swapchain format and color space.
    }
    (void)platform.center_window(window, *id);
}
```

Enumerate output geometry, refresh rates, modes and capabilities with `displays`, `display_modes` and `display_capabilities`. Use `metrics`, `safe_area` and `window_icc_profile` where available. Callback views are borrowed. Display and mode IDs are transient; coordinates follow native backend conventions.

HDR hardware capability, active desktop HDR, tearing support and VRR are distinct. Unknown properties remain unknown rather than being inferred from unsupported metadata. Windows uses DXGI/DisplayConfig; X11 uses RandR and, when available, EDID and driver output properties; Cocoa exposes available EDR information. VRR detection and control are not uniformly available.

`set_display_mode` and `set_display_hdr` explicitly request system configuration changes where supported. Save the original enumerated mode and restore it explicitly; no settings are changed automatically on window creation or teardown. HDR capability does not guarantee renderer color-space or surface format support.

The optional Windows DDC/CI module exposes physical monitor brightness and contrast through `physical_monitor_count`, `monitor_control` and `set_monitor_control`. Queries may be slow or unsupported on a monitor; keep them off the render hot path. Native HDR, VRR and monitor control require physical hardware verification.

## Graphics integration

UWF does not create a renderer or manage GPU resources, render passes, synchronization or presentation automatically.

| API | Integration |
| --- | --- |
| Vulkan | Enable `UWF_VULKAN`; use `uwf::vulkan::required_extensions(platform.backend())` and `uwf::vulkan::create_surface(...)` with the application's instance and `vkGetInstanceProcAddr`. Vulkan SDK headers are required; the application owns loading and destruction. |
| OpenGL / OpenGL ES | Enable `UWF_OPENGL`; select `GraphicsApi::opengl`, create a `uwf::gl::Context`, load functions with `proc()`, resize the drawable where required, present with `swap()` and destroy explicitly. No WGL multisample pixel-format implementation. |
| Direct3D 12 | Enable `UWF_DX12` on Windows; select `GraphicsApi::direct3d12` and use `uwf::dx12::create_swapchain` with the application's DXGI factory and DIRECT queue. The caller owns COM references, buffers and synchronization. |
| Metal | Select `GraphicsApi::metal`; `uwf::metal::layer()` exposes a borrowed CAMetalLayer supplied by Cocoa/UIKit. The caller owns Metal resources and presentation. |

The OpenGL context must be released before transferring it to a render thread. Destroy contexts, swapchains and Vulkan surfaces before destroying their windows or native layers. Vulkan portability extensions, rendering formats and device features remain the application's responsibility. DX12 helpers include tearing support queries and supported swapchain color-space selection.

## Input and peripheral devices

### Keyboard, mouse, touch and pen

The input system exposes current state, frame deltas and ordered events. `Key` uses USB HID usage codes for common physical keys, with separate library-defined media and other extended keys. Native translation may be incomplete; unknown native controls are preserved in raw events. Mouse events retain native click coordinates. Touch/pen attributes expose contact ID, pressure and tilt where supported.

Use `EventMode::hybrid` for key/button transitions with aggregated motion, or `EventMode::state` when only the current state matters. State-only mode does not retain every transition. Text and composition callbacks are separate from physical key state. Per-window `set_text_input_enabled` gates text delivery, not OS IME activation or mobile soft keyboards. Full native IME and gesture coverage varies.

Relative pointer mode on Win32/XCB requires `Config::raw_mouse=true` and a focused window. It hides/confines the pointer, releases on focus loss, hiding or destruction, and must be explicitly re-enabled. Do not assume confinement is updated on every Win32 resize. `global_pointer` and `warp_global_pointer` use the backend's native desktop coordinates and queried button availability.

### Native device inventory

`enumerate_devices`, `enumerate_hid` and the Android JNI inventory adapter obtain names and metadata from the OS, not a hardcoded model database. Missing data remains unknown; names are not stable identifiers. Classification is best-effort and interfaces may overlap.

```cpp
#include <uwf/uwf.hpp>
#include <cstdio>

int main()
{
    const auto status = uwf::enumerate_devices(
        [](void*, const uwf::DeviceInfo& device) noexcept {
            if (!device.name.empty()) {
                std::printf("%.*s\n", int(device.name.size()), device.name.data());
            }
            return true;
        });
    return status ? 0 : 1;
}
```

String views are valid only during the visitor. Copy them if needed afterward. Linux `DeviceWatch` uses inotify for explicit input-node change notifications, independently of `Platform::wait`. Device changes are a reason to rescan, not unique physical device identifications. Permissions and driver support govern available metadata.

### Gamepads, joysticks and mappings

`uwf::Gamepads` supports semantic controller state via XInput, Linux evdev, Apple GameController or explicit caller providers. Initialization, sampling, rumble and Linux refresh are explicit; no gamepad polling or enumeration occurs in `Platform::update()`. Linux caches semantic event state at `SYN_REPORT`, normalizes changed axes only, and obtains initial/recovery snapshots from the kernel. Physical-device latency and behavior require hardware testing.

`GamepadButton` provides 30 distinct named semantic flags and `GamepadAxis` describes common sticks and triggers. The standard mask is a fast semantic representation, not a maximum hardware button count. Raw controls are separate: `Gamepads::raw_buttons` exposes backend/provider codes; `Joystick` provides caller-sized axes, buttons, hats, names and batches of raw evdev or virtual-source events. XInput's four slots and standard flags reflect its native API limits. Raw Apple gamepad buttons are unsupported.

`ButtonState` is an optional sparse held-control tracker; it grows beyond inline capacity and can be reserved. `ButtonMap`, `AxisBinding`, `mapped_button`, `mapped_axis` and typed semantic enums cover keyboard, mouse, gamepad, wheel, flight, joystick, pen, touch and HID vocabulary. `PreparedGamepadMapping` validates caller-defined raw buttons, axes, hat directions and threshold bindings once, then reads stable indices without allocating. No built-in device model database or automatic vendor-protocol inference is provided.

### Virtual devices

`VirtualJoystick` is an application-owned source with caller-defined controls and optional event storage, generation-checked opened handles, packet counters and output callbacks for rumble, trigger rumble and RGB LEDs. Optional balls, touchpads, sensor and power capabilities allocate auxiliary state only when requested.

```cpp
uwf::VirtualJoystick controller;
constexpr std::uint32_t fingers[] = {2, 4};
constexpr uwf::JoystickSensorDesc sensors[] = {
    {uwf::SensorType::gyroscope, 200.f}
};

if (controller.attach({
    .buttons = 2048,
    .name = "Application controller",
    .auxiliary = {.balls = 1, .fingers_per_touchpad = fingers,
                  .sensors = sensors, .power = true}
})) {
    auto* aux = controller.auxiliary();
    (void)aux->set_touch(0, 1, {0.5f, 0.25f, 1.f, true});
    (void)aux->set_sensor(0, {0.f, 1.f, 0.f}, 1000);
    (void)aux->add_ball(0, 10, -5);
    (void)aux->set_power({uwf::DevicePowerState::charging, 75});
}
```

Use `Joystick::open(controller)` for the standard read interface and `read_auxiliary` for the independent auxiliary event stream. `take_ball` consumes accumulated relative movement. Sensor timestamps are caller-supplied nanoseconds. Sources must outlive registrations and opened handles; detach invalidates previous views. Use one owner thread or external synchronization. `reserve_events` can preallocate event storage.

`VirtualJoystickRegistry` provides an explicit inventory with stable registration IDs. `VirtualGamepads` adapts its registered sources and prepared runtime mappings to the `Gamepads` provider API. Keep the registry, adapter and sources alive until provider shutdown. Removed slots may be reused. These capabilities are application-local, not system-wide emulated devices or automatic physical sensor/battery discovery.

### HID and haptics

`HidDevice` provides explicit enumeration, open/close, input/output and feature reports for supported native backends. `parse_hid_report` exposes report IDs, field offsets, widths, logical bounds, flags and usage ranges. Scalar decoding and encoding support signed/unsigned values up to 32 bits; bulk decoding handles homogeneous fields. The parser does not perform unit scaling, collection hierarchy enumeration or alternative local delimiters. Windows `HidDecoder` uses native preparsed data with reusable scratch space; value arrays are not fully supported. Use correct report IDs, sizes and permissions.

The optional Linux evdev `Haptics` module queries driver capabilities and supports uploading, playing, stopping and erasing advertised rumble, constant, ramp, periodic, condition, gain and autocenter effects. No background thread is used. Physical effects depend on the driver/device.

## Performance, lifetime and errors

- Portable C++ algorithms designed for compiler inlining and autovectorization. No handwritten SIMD/assembly or unconditional fast-math flags.
- Explicit, nonblocking event pumps; no mandatory sleep, background peripheral scanning, logging or clipboard polling.
- Inline storage for common cases, growable event/control buffers, caller-owned spans and views. Growth and native calls can allocate; reserve capacity for latency-sensitive work.
- Disable snapshots with `UWF_SNAPSHOTS=OFF` and use owner-thread `state_view()` to avoid publication copies. The view must not survive the next mutating owner call.
- Disable both threading and snapshots for a single-owner build. With threading enabled, `post()` queues commands and can wake an idle owner; the owner still executes the commands during pumping.
- For event-driven applications, call `wait()` or `wait(timeout_ms)` after handling a frame. Wait can return early and is not an update. On mobile, the host owns waiting. Infinite headless waiting requires threading.
- Optional `Config::timestamp_events=false` skips clock queries when no timestamp is supplied. Disable text or raw input only when those semantics are unnecessary.

Release builds with LTO enable whole-program optimization. `UWF_NATIVE_TUNING=ON` is intended only for the build host as deployment target, not generic binaries or cross-compilation. See [performance methodology and measurements](docs/PERFORMANCE.md); synthetic measurements do not establish native-system latency, idle CPU or a performance advantage over another library.

Platform lifecycle, native mutators and borrowed state views belong to the owner thread. Explicitly shut down initialized resources. Native handles are borrowed, including wl_surface and CAMetalLayer; do not destroy them independently.

Fallible operations return `Status` or `Result<T>` (`std::expected`). `Status::code` is a typed `uwf::Error` and `Status::native` carries a numeric native detail when available. Unsupported operations return `Error::unsupported`. There are no global error strings, implicit logging or ordinary error popups.

An optional `Config::error_handler` receives asynchronous errors on the owner thread outside library locks. Without a handler, the first asynchronous failure within a pump is returned by that pump. A successful `post()` confirms enqueueing, not successful command execution. Callbacks must not reenter platform lifecycle or native mutators.

## Example and verification

`examples/example.cpp` is the single interactive example and `uwf_example` is its executable. It uses only UWF and standard C++ headers, with explicit window, input, device, monitor, clipboard and controller diagnostics. Run with `--opengl` when the OpenGL adapter is enabled. Press P to disable periodic gamepad sampling; the example prints its keyboard shortcuts on startup. It is not a rendering benchmark.

Automated tests and benchmarks are separate targets. On Linux, `scripts/test_headless.sh` exercises portable full, no-snapshot and minimal configurations without a desktop SDK. See the [test results](docs/TEST_RESULTS.md) and [backend coverage](docs/STATUS.md) for verified configurations and outstanding native/hardware checks.
