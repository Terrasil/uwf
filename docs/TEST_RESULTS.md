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

- Release, C++26 compiler mode, XCB: build PASS; ctest core and error_api PASS; xvfb-run tpl_native_test PASS.
- Debug, C++23, headless, AddressSanitizer + UndefinedBehaviorSanitizer: build PASS; ctest core and error_api PASS.
- New tests cover typed direct failures, instance-local async error callbacks, owner-thread callback delivery, command ordering, no error events in the input queue, no retained failure between pumps, callback-free first-failure return, successful commands after failures, frame resets, close and destruction handling, reentrant polling rejection, and invalid window detection.
- No Windows PE executable, Wayland compositor/build, Apple SDK, Android NDK, Vulkan headers, real GPU surface, non-x86-64 target, or comparative SDL benchmark was available in this test environment. Windows runtime resolution is not proven fixed on the user's machine. No claim of full C++26 feature support from the successful C++26-mode build.

This revision changes the error API and frame update path, not backend feature completeness. Native event delivery failure callbacks outside an active pump have no enclosing pump return value; applications needing those notifications should configure the callback.


## 0.5.1 diagnostic example regression

Linux x86-64, GCC 14.2, Debug, C++26 mode, LTO disabled: four CTest tests passed. Native XCB smoke test passed under Xvfb. `tests/x11_demo.py` passed with XTest-generated keyboard press/release (A, Escape), mouse movement, click press/release at (40, 50), and scroll. Console output was verified and demo returned 0. No native Windows runtime or physical gamepad test. Core implementation is unchanged.
