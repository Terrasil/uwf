#include <tpl/devices.hpp>
#import <GameController/GameController.h>
extern "C" tpl::Status tpl_ios_devices(tpl::DeviceVisitor visitor,void* context) noexcept {@autoreleasepool{
    auto emit=[&](id device,tpl::DeviceKind kind,NSString* name){tpl::DeviceInfo d{};d.kinds=kind;d.native_id=reinterpret_cast<std::uintptr_t>(device);if(const char* text=[name UTF8String]){d.name=text;if(!d.name.empty())d.name_source=tpl::DeviceNameSource::system;}return visitor(context,d);};
    for(GCController* controller in GCController.controllers)if(!emit(controller,tpl::DeviceKind::gamepad,controller.vendorName))return {};
    if(@available(iOS 14.0,*)){if(auto* keyboard=GCKeyboard.coalescedKeyboard)if(!emit(keyboard,tpl::DeviceKind::keyboard,keyboard.vendorName))return {};for(GCMouse* mouse in GCMouse.mice)if(!emit(mouse,tpl::DeviceKind::mouse,mouse.vendorName))return {};}
    return {};
}}
