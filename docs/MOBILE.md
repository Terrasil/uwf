# Mobile surface integration (experimental)

This revision is a host adapter, not an Android/iOS application framework. Android NativeActivity/GameActivity or a Java/Kotlin host owns its application lifecycle. An iOS UIKit host owns UIWindow, UIView, scene lifecycle and run loop. Run tpl calls on the selected owner thread (main thread on iOS); the host must serialize operations. No OS-specific input collection, IME or touch API is implemented. Host can forward existing tpl Event types via feed_mobile_event. The Android native window is reference counted via ANativeWindow_acquire/release; UIKit CAMetalLayer is retained/released.

1. Initialize Platform and create a logical window once. Mobile backend supports one logical window. No surface exists until attachment.
2. In the native surface available callback (forwarded to the owner), call `attach_surface(window, {native_handle, pixel_width, pixel_height})`. Check return value. The pointer is ANativeWindow* on Android, CAMetalLayer* on iOS. The host configures its view/layer size and scale. The backend sets both logical and pixel dimensions to the supplied size for now.
3. Query native_handle and create VkSurfaceKHR. Create swapchain only when surface is valid and dimensions are positive. Drive poll from the host event/frame callback; do not block mobile UI with wait(). Forward compatible events with feed_mobile_event.
4. On surface destruction, stop rendering and synchronize with the renderer; destroy swapchain and VkSurfaceKHR BEFORE calling detach_surface. A retained native reference does not guarantee validity of the underlying drawable. The host must coordinate completion with OS lifecycle callbacks. Use detach before replacing an attached handle.
5. For a new surface call attach_surface again. Do not retain old borrowed handles. Host must send updated sizes using feed_mobile_event with resized and pixel_resized when necessary.
6. Destroy surface, detach, destroy logical window, and shutdown at final teardown.

The host must arrange for background/foreground transitions, resizing, safe areas, input, and platform-specific packaging. There is no complete NativeActivity/JNI glue or UIKit app delegate in this release. No APK, IPA or device build was tested.
