#import <UIKit/UIKit.h>
#import <QuartzCore/CAMetalLayer.h>
extern "C" void uwf_retain_layer(void* p) noexcept { [(CAMetalLayer*)p retain]; }
extern "C" void uwf_release_layer(void* p) noexcept { [(CAMetalLayer*)p release]; }
extern "C" bool uwf_ui_main_thread() noexcept { return [NSThread isMainThread]; }
