#include <uwf/devices.hpp>
#import <GameController/GameController.h>
extern "C" uwf::Status uwf_ios_devices(uwf::DeviceVisitor visitor,void* context) noexcept {@autoreleasepool{
    auto emit=[&](id device,uwf::DeviceKind kind,NSString* name){uwf::DeviceInfo d{};d.kinds=kind;d.native_id=reinterpret_cast<std::uintptr_t>(device);if(const char* text=[name UTF8String]){d.name=text;if(!d.name.empty())d.name_source=uwf::DeviceNameSource::system;}return visitor(context,d);};
    for(GCController* controller in GCController.controllers)if(!emit(controller,uwf::DeviceKind::gamepad,controller.vendorName))return {};
    if(@available(iOS 14.0,*)){if(auto* keyboard=GCKeyboard.coalescedKeyboard)if(!emit(keyboard,uwf::DeviceKind::keyboard,keyboard.vendorName))return {};for(GCMouse* mouse in GCMouse.mice)if(!emit(mouse,uwf::DeviceKind::mouse,mouse.vendorName))return {};}
    return {};
}}
