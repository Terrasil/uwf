# Verification 0.3.0

Environment: Linux x86-64, GCC 14.2.0, CMake 3.31.6, Ninja.

- Release, C++26 compiler mode, XCB: build PASS; ctest core and error_api PASS; xvfb-run tpl_native_test PASS.
- Debug, C++23, headless, AddressSanitizer + UndefinedBehaviorSanitizer: build PASS; ctest core and error_api PASS.
- New tests cover typed direct failures, instance-local async error callbacks, owner-thread callback delivery, command ordering, no error events in the input queue, no retained failure between pumps, callback-free first-failure return, successful commands after failures, frame resets, close and destruction handling, reentrant polling rejection, and invalid window detection.
- No Windows PE executable, Wayland compositor/build, Apple SDK, Android NDK, Vulkan headers, real GPU surface, non-x86-64 target, or comparative SDL benchmark was available in this test environment. Windows runtime resolution is not proven fixed on the user's machine. No claim of full C++26 feature support from the successful C++26-mode build.

This revision changes the error API and frame update path, not backend feature completeness. Native event delivery failure callbacks outside an active pump have no enclosing pump return value; applications needing those notifications should configure the callback.
