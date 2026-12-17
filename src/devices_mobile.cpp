#include <uwf/devices.hpp>
#if defined(__ANDROID__)
#include <jni.h>
#include <memory>
#endif
namespace uwf {
Status enumerate_android_devices(void* opaque,DeviceVisitor visitor,void* context) noexcept {
    if(!opaque||!visitor)return {Error::invalid_argument};
#if defined(__ANDROID__)
    auto* env=static_cast<JNIEnv*>(opaque);if(env->ExceptionCheck())return {Error::native_failure};
    // InputDevice is a boot class. Use an explicit local reference frame, without retaining Java objects.
    if(env->PushLocalFrame(16)<0){if(env->ExceptionCheck())env->ExceptionClear();return {Error::out_of_memory};}
    struct Frame{JNIEnv* e;~Frame(){e->PopLocalFrame(nullptr);}} frame{env};
    auto fail=[&](){if(env->ExceptionCheck())env->ExceptionClear();return Status{Error::native_failure};};
    auto cls=env->FindClass("android/view/InputDevice");if(!cls)return fail();
    auto ids_fn=env->GetStaticMethodID(cls,"getDeviceIds","()[I");auto dev_fn=env->GetStaticMethodID(cls,"getDevice","(I)Landroid/view/InputDevice;");auto name_fn=env->GetMethodID(cls,"getName","()Ljava/lang/String;");auto sources_fn=env->GetMethodID(cls,"getSources","()I");auto vendor_fn=env->GetMethodID(cls,"getVendorId","()I");auto product_fn=env->GetMethodID(cls,"getProductId","()I");if(!ids_fn||!dev_fn||!name_fn||!sources_fn||!vendor_fn||!product_fn||env->ExceptionCheck())return fail();
    auto ids=static_cast<jintArray>(env->CallStaticObjectMethod(cls,ids_fn));if(!ids||env->ExceptionCheck())return fail();const auto n=env->GetArrayLength(ids);
    for(jsize k=0;k<n;++k){jint id{};env->GetIntArrayRegion(ids,k,1,&id);if(env->ExceptionCheck())return fail();auto dev=env->CallStaticObjectMethod(cls,dev_fn,id);if(env->ExceptionCheck())return fail();if(!dev)continue;
        DeviceInfo d{};d.native_id=static_cast<std::uintptr_t>(static_cast<std::uint32_t>(id));auto sources=static_cast<unsigned>(env->CallIntMethod(dev,sources_fn));auto vendor=env->CallIntMethod(dev,vendor_fn),product=env->CallIntMethod(dev,product_fn);if(env->ExceptionCheck())return fail();if(vendor>0)d.vendor_id=vendor;if(product>0)d.product_id=product;
        auto source=[&](unsigned flag){return (sources&flag)==flag;};if(source(0x101))d.kinds|=DeviceKind::keyboard;if(source(0x2002)||source(0x20004))d.kinds|=DeviceKind::mouse;if(source(0x401))d.kinds|=DeviceKind::gamepad;if(source(0x01000010))d.kinds|=DeviceKind::joystick;if(source(0x1002))d.kinds|=DeviceKind::touchscreen;if(source(0x4002))d.kinds|=DeviceKind::pen;if(source(0x00100008))d.kinds|=DeviceKind::touchpad;
        auto name=static_cast<jstring>(env->CallObjectMethod(dev,name_fn));if(env->ExceptionCheck())return fail();
        // JNI modified UTF-8 is not ordinary UTF-8. Decode UTF-16 to genuine UTF-8.
        char local[512];std::unique_ptr<char[]> extra;char* out=local;
        if(name){auto units=env->GetStringLength(name);if(units<0||std::size_t(units)>SIZE_MAX/3)return {Error::invalid_argument};if(std::size_t(units)*3>sizeof(local)){extra.reset(new(std::nothrow) char[std::size_t(units)*3]);if(!extra)return {Error::out_of_memory};out=extra.get();}auto* text=env->GetStringChars(name,nullptr);if(!text)return fail();std::size_t used=0;for(jsize i=0;i<units;++i){std::uint32_t u=text[i];if(u>=0xd800&&u<=0xdbff&&i+1<units&&text[i+1]>=0xdc00&&text[i+1]<=0xdfff){u=0x10000+((u-0xd800)<<10)+(text[++i]-0xdc00);}else if(u==0||(u>=0xd800&&u<=0xdfff))u=0xfffd;if(u<0x80)out[used++]=char(u);else if(u<0x800){out[used++]=char(0xc0|(u>>6));out[used++]=char(0x80|(u&63));}else if(u<0x10000){out[used++]=char(0xe0|(u>>12));out[used++]=char(0x80|((u>>6)&63));out[used++]=char(0x80|(u&63));}else{out[used++]=char(0xf0|(u>>18));out[used++]=char(0x80|((u>>12)&63));out[used++]=char(0x80|((u>>6)&63));out[used++]=char(0x80|(u&63));}}env->ReleaseStringChars(name,text);d.name={out,used};if(used)d.name_source=DeviceNameSource::system;env->DeleteLocalRef(name);}
        const bool keep=visitor(context,d);env->DeleteLocalRef(dev);if(!keep)break;
    }return {};
#else
    (void)context;return {Error::unsupported};
#endif
}
}
