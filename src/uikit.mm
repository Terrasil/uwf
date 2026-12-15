#import <UIKit/UIKit.h>
#import <QuartzCore/CAMetalLayer.h>
extern "C" void tpl_retain_layer(void* p) noexcept { [(CAMetalLayer*)p retain]; }
extern "C" void tpl_release_layer(void* p) noexcept { [(CAMetalLayer*)p release]; }
extern "C" bool tpl_ui_main_thread() noexcept { return [NSThread isMainThread]; }
