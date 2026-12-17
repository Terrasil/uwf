# Test results 0.20.0 (UWF)

Linux x86-64, GCC 14.2, C++26 language mode, -O3 -flto=auto,
direct g++/ar build through scripts/test_headless.sh:

- Full portable configuration: 18/18 tests.
- Threading enabled, snapshots disabled: 16/16 tests.
- Minimal single-thread, optional peripherals disabled: 11/11 tests.
- Unified example built in all three configurations.
- New headers joystick_aux.hpp and virtual_gamepads.hpp compiled directly.

New synthetic tests cover evdev report boundaries, packet changes, analog
and digital trigger precedence, hat/physical D-pad overlap, overflow recovery
and repeat events; virtual source auxiliary capability sizes, saturating
relative motion, touch/sensor/power validation, queue draining, generation
checks, raw 2048-button access, prepared gamepad mapping and rumble forwarding.

No desktop SDK headers, CMake executable or physical input devices available
in this environment. No Windows, XCB, Wayland, Cocoa, mobile, HDR/VRR or
physical-device verification in this release. The Windows clipboard private
format name change is source-only. No measured native gamepad performance
comparison. Historical results follow.

# Test results 0.19.0 (UWF)

Linux x86-64, GCC 14.2, C++26 language mode, -O3 -flto=auto,
explicit direct g++/ar build (CMake and desktop SDK headers were absent).
Final source tests: full portable configuration **16/16**, threaded without
snapshots **14/14**, minimal single-thread all optional peripheral modules
disabled **11/11**. This configuration uses the headless window backend,
plus Linux platform-specific peripheral sources where enabled. Unified example
was compiled with full/no-snapshot/minimal header configurations. Inventory
returned unavailable (no /dev/input in this VM), handled by the test. Not a
physical device test. CMake file source references and script syntax checked;
CMake itself was not executed in this turn.

New tests: all byte values for alpha/channel products, randomized buffer
conversion, in-place and short/overlap handling; bulk HID equivalence for
32 bit widths x 8 alignments x signed/unsigned, mismatched bounds; registry
lifetime and ID invalidation, 4,097 buttons, hats, name, packet, output callback,
mapped hats and axis thresholds; per-window text gate and transient parent.
Updated native Win32 and XCB test sources were not run.

Benchmark results are in PERFORMANCE.md and docs/benchmarks. Empty headless
frame: 4.22480 ns (0.18 baseline) versus 3.95434 ns (UWF 0.19); overlapping
observed distributions. No SDL bench, idle/RSS or physical hardware run.

New Win32, XCB, Cocoa, mobile and Wayland native source is not certified:
target SDKs unavailable. Existing old-version results below are historical
and must not be interpreted as native verification of 0.19.0.

# Test results 0.18.0

Linux x86_64, GCC 14.2, CMake/Ninja, Release, C++26 language mode (not full native reflection), LTO. Full configuration XCB, OpenGL and DX12 on: **14/14** CTest; snapshots off: **12/12** CTest; minimal headless single-thread, optional modules off: **9/9** CTest. DX12 tests on Linux exercise unsupported/API behavior only. Manual Xvfb tests: native smoke, display native, SDL parity native (including simultaneous MIME payloads independently retrieved by another client), desktop, Mesa OpenGL 4.5 Core, relative mouse mode (XTest raw 7,9; focus loss, hide, destruction; global cursor warp/query). Unified example built; its interactive keyboard shortcuts were not all exercised. No native Windows, Cocoa, Wayland, iOS, Android, Vulkan SDK or GCC 16 reflection verification. No physical peripheral/display or direct SDL3 benchmark.

Headless benchmark: 7 alternating process runs, same build options Release/LTO, threading ON, snapshots OFF, C++26, OpenGL/DX12 ON, CPU 0. Each run is median of nine one-million-iteration updates. Raw run medians:

```
0.17.0: [3.34068, 3.46931, 3.09088, 3.05056, 2.98176, 4.70761, 5.40518]; median=3.340680 ns
0.18.0: [2.82649, 2.8119, 2.608, 2.54813, 3.47342, 2.58304, 4.3944]; median=2.811900 ns
```

Difference in run medians -15.83%; spread overlaps and late runs were noisy. No measured headless regression in this test, not proof of overall improvement. No new native-window throughput, RSS or idle CPU measurements.

Historical results follow.

# Test results 0.17.0

Linux x86_64, AMD EPYC 9V74, GCC 14.2, CMake/Ninja, Release, C++26 language mode, LTO, XCB, OpenGL enabled. Native GCC 16 reflection unavailable. Snapshot-off threaded configuration: 10/10 CTest tests passed. Xvfb manual tests: parity native (aspect hints, transient owner, keyboard grab, screensaver, SHAPE, binary clipboard between clients, ICC transport), native smoke, desktop, display native, OpenGL 4.5 Core, comprehensive demo with XTest raw keyboard/button/relative-motion and normal events passed. Xvfb has no desktop WM; the modal request was accepted by XCB, not tested for actual modality. ICC test used synthetic property bytes, not a physical monitor profile. The demo confirmed distinct XInput source IDs and exact dx=7/dy=9.

Frame benchmark: 7 alternating runs, 9 internal measurements each, 1,000,000 empty headless updates per internal run, pinned to CPU 0, snapshots OFF, threading ON, same compiler and flags for both releases. Median of run medians: 0.9.0 3.17215 ns; 0.17.0 2.78599 ns. One 0.9.0 run was an obvious slow outlier; retained in the median. No measured headless regression, but no general speedup claim. Native throughput, Windows batch, SDL3 performance, physical peripherals, CPU idle and RSS not rebenchmarked.

Full (snapshots ON, OpenGL ON): 12/12 CTest tests passed.

Minimal (headless, single-thread, optional modules disabled): 9/9 CTest tests passed.

Struct sizes, same compiler/settings: Input 96 -> 96 B, WindowState 144 -> 144 B, internal Record 264 -> 312 B, Platform 18832 -> 19032 B. The additional record fields are for optional window features; no mandatory per-frame calls or allocation.

# Verification 0.9.0

Linux x86-64, GCC 14.2, C++26 mode (supported subset), Release/LTO, XCB, OpenGL and DX12 modules ON: 12/12 CTest passed. Minimal headless configuration, threading/snapshots/gamepad/joystick/HID/haptics/monitor-control/dialogs OFF: 8/8 CTest passed. Native XCB smoke, desktop/clipboard, SHAPE passthrough toggle, display/RandR and Mesa 4.5 Core OpenGL tests passed under Xvfb. Unified example compiled. Isolated HID layout/codec test passed AddressSanitizer and UndefinedBehaviorSanitizer. HID test covers 2048 button usages, independent input/output offsets and IDs, global push/pop, signed 12-bit fields, every alignment and scalar width 1–32, invalid/truncated descriptors and short/wrong-ID reports. Haptics tested for closed/invalid paths; Linux hotplug watcher opened, checked nonblocking and closed. No physical peripheral, hotplug event, hardware HDR/VRR/DDC/CI, Win32/WGL/DX12, native Wayland, Apple, Android, Vulkan SDK or GCC 16 reflection verification. DX12 on Linux checks unsupported/API behavior only.

Pinned CPU 2, alternating process order, snapshots OFF, threading ON, Release/LTO, same compiler/options, five runs per version (each run median of nine million-iteration empty headless updates):

- 0.8.1: 2.87463, 3.65574, 3.49939, 2.88370, 2.94186 ns; median 2.94186 ns.
- 0.9.0: 2.91142, 2.86002, 3.13364, 3.12737, 3.03697 ns; median 3.03697 ns.

Difference +3.23%, ranges overlap. Shared environment noise prevents concluding a meaningful regression or improvement. Earlier unpinned runs also showed significant variability. No direct SDL3 benchmark, no new RSS or idle CPU measurements, and no new native-window throughput measurement. New modules do not add mandatory work to the platform update path.

# Verification 0.8.1

Linux x86-64, GCC 14.2, C++26 mode (supported subset), Release/LTO, OpenGL and DX12 modules ON. Tests: 11/11 full configuration; 9/9 snapshots OFF; 8/8 minimal headless, no threading/gamepad/HID/joystick/dialogs. Native XCB, desktop/RandR and Mesa OpenGL 4.5 smoke tests passed. New tests exercise 2048 distinct raw button IDs with growth, UINT32_MAX, duplicate presses, releases, independent domains, focus loss and compile-time bindings. No physical controllers, Windows, Wayland, Apple, Android, Vulkan SDK or native GCC 16 reflection verification. DX12 on Linux checks API/unsupported behavior only.

Interleaved empty headless frame runs, same build options snapshots OFF/threading ON/LTO, 0.8.0 medians: 3.24911, 2.86083, 3.39086 ns; 0.8.1: 2.79845, 3.37622, 4.01977 ns. Median across three runs 3.249 vs 3.376 ns; run-to-run spread overlaps, insufficient to establish a regression or gain. No direct SDL3 benchmark. `sizeof(Input)` measured with identical GCC 14.2 options: 120 -> 96 bytes (-20%); `sizeof(WindowState)` 168 -> 144 bytes (-14.3%). No new RSS or idle measurements.

# Verification 0.8.0

Linux x86-64, GCC 14.2, C++26 mode (supported subset), Release/LTO, XCB, OpenGL and DX12 modules ON. Full snapshots/threading: 10/10 CTest passed. Snapshots OFF: 8/8 CTest passed. Native XCB display test under Xvfb verified enumeration, query, current mode no-op, centering and window/display association. Native XCB and desktop/clipboard tests passed. XCB EGL OpenGL 4.5 Core Mesa test passed. The EDID unit test verifies synthetic HDR metadata, invalid checksums, truncation and normalization. No physical HDR/VRR monitor, real mode switch, Windows/DX12, macOS, Wayland, Android/iOS, Vulkan SDK or GCC 16 reflection validation.

Interleaved frame benchmark, same Release/LTO flags, snapshots OFF/threading ON, OpenGL/DX12 ON, headless: 0.7.0 median ns per run = 3.13922, 3.20973, 2.83653; 0.8.0 = 3.15007, 3.29792, 2.85687. Medians across runs: 3.13922 vs 3.15007 ns (+0.35%, within observed variability). No measured meaningful regression in this synthetic empty-frame benchmark. No new memory, idle or SDL3 measurement. No new query/monitor polling in update().

# Verification 0.7.0

- Linux x86-64, GCC 14.2, Release, C++26 mode (supported subset), XCB, OpenGL/DX12 modules ON, default snapshots/threading, LTO OFF: 9/9 CTest PASS. Native XCB smoke, desktop clipboard/RandR tests, and XCB EGL context test under Xvfb passed. Mesa 25.0.7 reported OpenGL 4.5 Core; tested context creation, presentation, release/rebind and destruction. The DX12 test on Linux validates unsupported/API behavior, not a real swapchain.
- Unified X11 demonstration passed synthetic input tests (before the final empty-headless fast path change). No physical peripheral testing.
- Release/LTO with threading ON and snapshots OFF: three interleaved empty-headless benchmark runs (median ns per update, nine million-iteration samples per process). 0.6.5: 4.60529, 3.73919, 3.56675; 0.7.0 final: 3.63919, 3.54984, 3.41986. The initial new build regressed due to different LTO inlining decisions; the final build bypasses the slow pump path when headless, snapshots disabled and no commands pending. Shared-host timing is noisy. These results do not prove native window performance or superiority over SDL3. No new RSS or idle power measurements.
- Windows, macOS, iOS, Android, native Wayland, Vulkan SDK and native C++26 reflection unavailable here. New platform-specific sources require real compilation and runtime validation.

# Verification 0.6.5 (native appearance)

- Linux x86-64, GCC 14.2, C++26 mode (supported subset), Release/LTO XCB: 7/7 CTest PASS, native XCB smoke and desktop tests PASS, X11 unified demonstration under Xvfb/XTest PASS including new shortcuts and explicit unsupported responses. Snapshots OFF, gamepad/HID OFF: 5/5 CTest PASS and demo compiled.
- Added `uwf_appearance_test` for invalid enums, uninitialized platform, invalid window and unsupported feature errors. Updated `uwf_win32_resize_test` for 32 lock/unlock cycles with client/outer geometry checks, native edge/command filtering, minimize/maximize settings and theme calls. **No Windows SDK/compiler or desktop, no Xcode, no Wayland development libraries:** Win32/macOS theme code and Windows regression test remain uncompiled and unrun; visual behavior is not verified. Other mobile paths unchanged. No claim of full SDL3 parity.
- Three interleaved process runs, same Linux XCB Release/LTO build flags, threading ON and snapshots OFF, gamepad/HID ON: median of each run's nine one-million-iteration empty headless updates (ns): 0.6.4 = 4.89941, 3.95707, 5.26717; 0.6.5 = 4.41299, 4.21882, 4.21179. The shared environment is noisy. No demonstrated regression in this synthetic test; no performance claim about Win32 input or DWM. No new CPU/RSS measurement. Appearance settings are cold-path native calls; no added per-frame theme checks, periodic wakeups or renderer.

# Verification 0.6.4 (native window defaults)

- Linux x86-64, GCC 14.2, C++26 mode (supported subset), Release/LTO XCB: 6/6 CTest, native XCB smoke, desktop tests and X11 demo with XTest passed.
- Win32 test updated for native style flags and preservation of the client rectangle rather than caption-button locations. Windows SDK/compiler and desktop unavailable: native visual behavior and new test not verified.
- Wayland xdg-decoration protocol negotiation added where the XML and compositor support it. Wayland SDK and compositor unavailable here; new code not compiled or visually verified. No client-side fallback yet.
- No new performance benchmark. Native non-client emulation removed, no new per-frame polling or synchronization; two native-policy flags stored per window.

# Verification 0.6.3 (Win32 resize policy)

- Linux x86-64, GCC 14.2, C++26 mode (supported subset), Release/LTO, XCB: 6/6 CTest, native XCB smoke and desktop tests PASS. Changes are Win32-only; these tests check regression of the other build, not Windows behavior.
- Added `uwf_win32_resize_test` (Windows only, interactive desktop) to verify frame/client geometry across repeated resize lock/unlock, system commands and edge hit-testing, caption button rectangles/states where exposed, explicit resize, minimize/restore, caption toggle and initially locked creation. This test and the Win32 source were not compiled or run here (no MinGW compiler or Windows desktop). Shell Snap, DPI/theme-specific visual appearance and other backend behavior are not verified.
- No new performance benchmark. No public API or demonstration changes. No new per-frame polling, allocation, thread or synchronization.

# Verification 0.6.2 (portable public API)

- Linux x86-64, GCC 14.2, C++26 mode (implemented C++23 subset), Release/LTO, XCB: 6/6 CTest, native XCB smoke, desktop tests and `tests/x11_demo.py` PASS.
- Release/LTO XCB with threading, snapshots, gamepad and HID OFF: 4/4 CTest, portable example builds. Inventory remains available independently of optional HID transport.
- Public `enumerate_devices` invalid callback and empty inventory checks passed. Early-stop callback is conditionally checked when devices exist. This environment has no exposed `event*` devices, so classification, metadata and real-device early-stop are unverified.
- No native OS includes or OS-specific preprocessor branches in the example. Native Vulkan surface implementation moved from public header to source; Vulkan SDK absent here, so not compiled or linked in these builds. Windows/macOS inventory and all mobile paths unverified. No new performance benchmark; `Platform::update()` and existing input paths unchanged.

# Verification 0.6.1 (unified demo)

- Linux x86-64, GCC 14.2, Release/LTO, C++26 mode (supported C++23 subset): default full profile 5/5 CTest; snapshots OFF profile 3/3 CTest; XCB native and desktop tests PASS.
- Unified `uwf_example` compiled both with optional gamepad/HID modules enabled and with gamepad/HID/threading/snapshots disabled.
- `tests/x11_demo.py` under Xvfb/XTest PASS: startup inventory and display output, key press/release, mouse motion, exact click coordinates, scroll, cursor commands, clipboard round-trip, creation/destruction of second window, Escape exit. Animation selection exercised; actual cursor frames not visually inspected.
- No physical devices exposed in this environment; empty Linux device inventory and gamepad list are expected. Physical input inventory classification, actual gamepad and vibration, Windows/macOS compilation and mobile hosts remain unverified. No new library performance measurements: library source unchanged from 0.6.0.

# Verification 0.6.0

Linux x86-64, GCC 14.2, CMake 3.31.6, Ninja, Xvfb. C++26 compiler mode with implemented C++23 subset. Native reflection disabled.

- Release/LTO XCB full profile: 5/5 CTest (core, error_api, fast, wait_wake, input). Native window smoke PASS; desktop test PASS (display/screen geometry, clipboard in same instance and UTF-8 selection between two independent XCB connections, buffer size checking, wake from posted close command). XTest input demo PASS (keyboard, mouse, click coordinates, scroll, Escape). No real WM or physical device tests.
- Release/LTO XCB snapshots disabled: 3/3 tests PASS, desktop test PASS. Single-thread/headless/gamepad+HID disabled: 3/3 PASS. ASan+UBSan headless full profile: 5/5 PASS.
- `wait_wake`: prequeued command, producer posting while owner waits, 32 wake cycles, timeout, shutdown/reinit. Pointer packing, input mapping and cursor deadline helpers tested. Actual native touch/HID pressure/rumble not tested.
- Same configuration (Release/LTO, threading ON, snapshots OFF) empty headless update, alternating baseline/new runs; median of three per-run medians (9 trials of 1M updates each): 0.5.1: 3.209 ns; 0.6.0: 3.166 ns. Differences are within run-to-run variation. This is not a native-window or SDL benchmark.
- XCB minimal example, same configuration, no rendering or gamepads, 3-second `/proc` sample after startup on Xvfb: 0.5.1 timed wait(16): 0.664% of one core, 74.3 context switches/s, 1936 KiB RSS; 0.6.0 indefinite wait: 0.000% measured, 0 switches/s, 1940 KiB RSS. Earlier sample old ~62 switches/s, new 0. CPU tick and RSS resolution are coarse; not a universal OS result.
- Windows/Wayland/Apple/Android not built here; native SDKs unavailable. Vulkan adapter not recompiled with actual SDK; no GCC 16 reflection, physical gamepad, pen, HID or other-architecture test. No comparative SDL3 benchmark.

# Verification 0.5.0

Environment: Linux x86-64, GCC 14.2.0, CMake, Xvfb. C++26 compiler mode with supported C++23 subset; native reflection disabled.

- Release, XCB, LTO disabled: core, error_api, fast, input PASS. All three examples compiled. Native XCB smoke under Xvfb PASS (basic window, move, title, size, icon property, system and monochrome custom cursor, hide cursor, attention client message, size constraints, cursor warp).
- Debug, headless, AddressSanitizer + UndefinedBehaviorSanitizer: core, error_api, fast, input PASS.
- Release, headless, threading/snapshots/gamepad/HID disabled: fast/input PASS.
- New tests cover common key translation, invalid icon/cursor/size arguments, explicit cursor animation, caller-owned gamepad provider, Linux evdev discovery/refresh, HID enumeration and error paths. No physical input devices available; no actual HID report or force-feedback test.
- Xvfb has no desktop taskbar/WM: visible attention/flash, real icon display and EWMH policy not verified. Windows, Wayland, Apple, Android, Vulkan SDK and GCC 16 reflection paths not compiled here.
- No new comparative SDL benchmark. Earlier 0.4.0 headless measurements below are historical, not 0.5.0 results.

# Verification 0.4.0

Linux x86-64, GCC 14.2, C++26 mode (C++23 feature subset), Release/LTO for the frame measurements. Empty headless `update(window)`, nine trials of one million updates, median ns/update, no native event polling, no SDL comparison:

| Configuration | ns/update |
|---|---:|
| 0.3.0 baseline | 18.99 |
| 0.4.0 threading + snapshots | 15.67 |
| 0.4.0 threading, no snapshots | 3.09 |
| 0.4.0 single thread, no snapshots | 2.69 |

Different configurations provide different guarantees, so these numbers are not like-for-like across profiles. Results are environment-dependent.

Release full profile: core, error_api, fast, input tests PASS; XCB native smoke on Xvfb PASS. No-snapshot and single-thread profiles: fast/input PASS. ASan+UBSan headless full profile: all four tests PASS. Input test verifies click coordinates distinct from subsequent motion, release, retained state, focus reset, gamepad masks/axis helpers, and unsupported status on Linux. No physical gamepad or Windows compile/run. No Apple, Android, Wayland or Vulkan SDK verification. No guarantee of full C++26 reflection or SDL parity.

# Verification 0.3.0

Environment: Linux x86-64, GCC 14.2.0, CMake 3.31.6, Ninja.

- Release, C++26 compiler mode, XCB: build PASS; ctest core and error_api PASS; xvfb-run uwf_native_test PASS.
- Debug, C++23, headless, AddressSanitizer + UndefinedBehaviorSanitizer: build PASS; ctest core and error_api PASS.
- New tests cover typed direct failures, instance-local async error callbacks, owner-thread callback delivery, command ordering, no error events in the input queue, no retained failure between pumps, callback-free first-failure return, successful commands after failures, frame resets, close and destruction handling, reentrant polling rejection, and invalid window detection.
- No Windows PE executable, Wayland compositor/build, Apple SDK, Android NDK, Vulkan headers, real GPU surface, non-x86-64 target, or comparative SDL benchmark was available in this test environment. Windows runtime resolution is not proven fixed on the user's machine. No claim of full C++26 feature support from the successful C++26-mode build.

This revision changes the error API and frame update path, not backend feature completeness. Native event delivery failure callbacks outside an active pump have no enclosing pump return value; applications needing those notifications should configure the callback.


## 0.5.1 diagnostic example regression

Linux x86-64, GCC 14.2, Debug, C++26 mode, LTO disabled: four CTest tests passed. Native XCB smoke test passed under Xvfb. `tests/x11_demo.py` passed with XTest-generated keyboard press/release (A, Escape), mouse movement, click press/release at (40, 50), and scroll. Console output was verified and demo returned 0. No native Windows runtime or physical gamepad test. Core implementation is unchanged.
