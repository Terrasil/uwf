#include <tpl/devices.hpp>
#include <memory>
#include <cstring>
#include <climits>
#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <setupapi.h>
#include <hidsdi.h>
#elif defined(__linux__) && !defined(__ANDROID__)
#include <dirent.h>
#include <cstdio>
#include <cstdlib>
#include <cerrno>
#include <fcntl.h>
#include <linux/input.h>
#include <sys/ioctl.h>
#include <unistd.h>
#elif defined(__APPLE__)
#include <TargetConditionals.h>
#if TARGET_OS_IOS
extern "C" tpl::Status tpl_ios_devices(tpl::DeviceVisitor,void*) noexcept;
#endif
#if TARGET_OS_OSX
#define TPL_MAC_INVENTORY 1
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/hid/IOHIDManager.h>
#endif
#endif

namespace tpl {
namespace {
#if defined(_WIN32) || defined(TPL_MAC_INVENTORY)
// Only the occasional inventory operation allocates, if an OS string/list
// exceeds inline capacity. No allocation or retained state on the frame path.
template<class T,std::size_t N> struct Scratch {
    std::array<T,N> local{};
    std::unique_ptr<T[]> extra;
    T* get(std::size_t n) noexcept {
        if(n<=N)return local.data();
        if(n>static_cast<std::size_t>(PTRDIFF_MAX)/sizeof(T))return nullptr;
        extra.reset(new(std::nothrow) T[n]);return extra.get();
    }
};
#if defined(_WIN32)
std::string_view utf8_name(const wchar_t* wide,Scratch<char,512>& out) noexcept {
    if(!wide||!*wide)return {};auto size=WideCharToMultiByte(CP_UTF8,0,wide,-1,nullptr,0,nullptr,nullptr);if(size<=1)return {};
    auto* p=out.get(static_cast<std::size_t>(size));if(!p)return {};
    return WideCharToMultiByte(CP_UTF8,0,wide,-1,p,size,nullptr,nullptr)>0?std::string_view(p,static_cast<std::size_t>(size-1)):std::string_view{};
}
std::string_view windows_device_name(const wchar_t* path,Scratch<char,512>& out,DeviceNameSource& source) noexcept {
    // Zero requested access allows metadata queries on many protected HID collections.
    auto h=CreateFileW(path,0,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,0,nullptr);
    if(h!=INVALID_HANDLE_VALUE){wchar_t product[256]{};const bool ok=HidD_GetProductString(h,product,sizeof(product));CloseHandle(h);if(ok){product[255]=0;auto value=utf8_name(product,out);if(!value.empty()){source=DeviceNameSource::hardware;return value;}}}
    auto list=SetupDiCreateDeviceInfoList(nullptr,nullptr);if(list==INVALID_HANDLE_VALUE)return {};
    struct Guard{HDEVINFO h;~Guard(){SetupDiDestroyDeviceInfoList(h);}} guard{list};
    SP_DEVICE_INTERFACE_DATA iface{};iface.cbSize=sizeof(iface);
    if(!SetupDiOpenDeviceInterfaceW(list,path,0,&iface))return {};
    SP_DEVINFO_DATA info{};info.cbSize=sizeof(info);DWORD required=0;
    SetupDiGetDeviceInterfaceDetailW(list,&iface,nullptr,0,&required,nullptr);
    if(required<sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W))return {};
    Scratch<std::max_align_t,64> bytes;auto* raw=bytes.get((std::size_t(required)+sizeof(std::max_align_t)-1)/sizeof(std::max_align_t));if(!raw)return {};
    auto* detail=reinterpret_cast<SP_DEVICE_INTERFACE_DETAIL_DATA_W*>(raw);detail->cbSize=sizeof(*detail);
    if(!SetupDiGetDeviceInterfaceDetailW(list,&iface,detail,required,nullptr,&info))return {};
    for(auto property:{DWORD(SPDRP_FRIENDLYNAME),DWORD(SPDRP_DEVICEDESC)}){
        DWORD type=0,size=0;SetupDiGetDeviceRegistryPropertyW(list,&info,property,&type,nullptr,0,&size);if(size<sizeof(wchar_t)||size%sizeof(wchar_t))continue;
        Scratch<wchar_t,256> text;auto* buf=text.get(std::size_t(size)/sizeof(wchar_t)+1);if(!buf)continue;buf[size/sizeof(wchar_t)]=0;
        if(SetupDiGetDeviceRegistryPropertyW(list,&info,property,&type,reinterpret_cast<PBYTE>(buf),size,nullptr)&&type==REG_SZ){auto value=utf8_name(buf,out);if(!value.empty()){source=DeviceNameSource::system;return value;}}
    }
    return {};
}
#endif
DeviceKind hid_kind(unsigned page,unsigned usage) noexcept {
    if(page==1){switch(usage){case 2:return DeviceKind::mouse;case 4:return DeviceKind::joystick;case 5:return DeviceKind::gamepad;case 6:case 7:return DeviceKind::keyboard;default:break;}}
    if(page==0x0d){switch(usage){case 1:case 2:return DeviceKind::pen;case 4:return DeviceKind::touchscreen;case 5:return DeviceKind::touchpad;default:break;}}
    return DeviceKind::unknown;
}
#endif
#if defined(__linux__) && !defined(__ANDROID__)
// sysfs text attributes fit in a kernel page in ordinary configurations. Read
// up to the supplied buffer size; a missing/oversize value is left unknown.
std::string_view read_text(const char* path,std::span<char> buffer) noexcept {
    const int fd=::open(path,O_RDONLY|O_CLOEXEC);
    if(fd<0)return {};
    std::size_t used=0;
    while(used<buffer.size()){
        auto n=::read(fd,buffer.data()+used,buffer.size()-used);
        if(n<0&&errno==EINTR)continue;
        if(n<0){used=0;break;}
        if(n==0)break;
        used+=static_cast<std::size_t>(n);
    }
    ::close(fd);
    if(used==buffer.size())return {}; // never silently truncate a property
    while(used&&(buffer[used-1]=='\n'||buffer[used-1]=='\r'))--used;
    buffer[used]=0;
    return {buffer.data(),used};
}
std::optional<std::uint32_t> read_hex(const char* path) noexcept {
    char buffer[32];if(read_text(path,buffer).empty())return {};
    char* end=nullptr;errno=0;auto n=std::strtoul(buffer,&end,16);
    if(errno||end==buffer||*end||n>UINT32_MAX)return {};
    return static_cast<std::uint32_t>(n);
}
template<std::size_t N> bool bit(const std::array<unsigned long,N>& a,unsigned k) noexcept {
    constexpr unsigned bits=sizeof(unsigned long)*CHAR_BIT;
    return k/bits<N&&(a[k/bits]&(1ul<<(k%bits)));
}
void classify_udev(const char* path,DeviceInfo& d) noexcept {
    auto* f=std::fopen(path,"r");if(!f)return;
    char line[512];
    while(std::fgets(line,sizeof(line),f)){
        std::string_view s(line);
        if(s=="E:ID_INPUT_KEYBOARD=1\n")d.kinds|=DeviceKind::keyboard;
        else if(s=="E:ID_INPUT_MOUSE=1\n")d.kinds|=DeviceKind::mouse;
        else if(s=="E:ID_INPUT_JOYSTICK=1\n")d.kinds|=DeviceKind::joystick;
        else if(s=="E:ID_INPUT_TOUCHPAD=1\n")d.kinds|=DeviceKind::touchpad;
        else if(s=="E:ID_INPUT_TOUCHSCREEN=1\n")d.kinds|=DeviceKind::touchscreen;
        else if(s=="E:ID_INPUT_TABLET=1\n")d.kinds|=DeviceKind::pen;
    }
    std::fclose(f);
}
void classify_evdev(int fd,DeviceInfo& d) noexcept {
    constexpr unsigned bits=sizeof(unsigned long)*CHAR_BIT;
    std::array<unsigned long,(KEY_MAX+bits)/bits> keys{};
    std::array<unsigned long,(REL_MAX+bits)/bits> rel{};
    std::array<unsigned long,(ABS_MAX+bits)/bits> abs{};
    (void)ioctl(fd,EVIOCGBIT(EV_KEY,sizeof(keys)),keys.data());
    (void)ioctl(fd,EVIOCGBIT(EV_REL,sizeof(rel)),rel.data());
    (void)ioctl(fd,EVIOCGBIT(EV_ABS,sizeof(abs)),abs.data());
    if(bit(keys,KEY_A)&&bit(keys,KEY_Z))d.kinds|=DeviceKind::keyboard;
    if(bit(keys,BTN_MOUSE)&&bit(rel,REL_X)&&bit(rel,REL_Y))d.kinds|=DeviceKind::mouse;
    if(bit(keys,BTN_GAMEPAD))d.kinds|=DeviceKind::gamepad;
    if(bit(keys,BTN_JOYSTICK))d.kinds|=DeviceKind::joystick;
    if(bit(keys,BTN_TOOL_PEN))d.kinds|=DeviceKind::pen;
    if(bit(abs,ABS_MT_POSITION_X))d.kinds|=DeviceKind::multitouch;
    if(has_kind(d.kinds,DeviceKind::mouse)){
        unsigned n=0;for(unsigned i=BTN_MOUSE;i<BTN_JOYSTICK;++i)n+=bit(keys,i);d.button_count=n;
    }
    if(has_kind(d.kinds,DeviceKind::keyboard)){
        unsigned n=0;for(unsigned i=1;i<BTN_MISC;++i)n+=bit(keys,i);d.key_count=n;
    }
    input_id id{};if(ioctl(fd,EVIOCGID,&id)==0){d.vendor_id=id.vendor;d.product_id=id.product;}
}
#endif
}

Status enumerate_devices(DeviceVisitor visitor,void* context) noexcept {
    if(!visitor)return {Error::invalid_argument};
#if defined(_WIN32)
    Scratch<RAWINPUTDEVICELIST,32> list;
    RAWINPUTDEVICELIST* entries=nullptr;UINT count=0;
    // The device list can grow between query and retrieval. Retry only on that race.
    for(;;){
        if(GetRawInputDeviceList(nullptr,&count,sizeof(RAWINPUTDEVICELIST))==UINT(-1))return {Error::native_failure,GetLastError()};
        if(!count)return {};
        entries=list.get(count);if(!entries)return {Error::out_of_memory};
        auto n=GetRawInputDeviceList(entries,&count,sizeof(RAWINPUTDEVICELIST));
        if(n!=UINT(-1)){count=n;break;}
        auto err=GetLastError();if(err!=ERROR_INSUFFICIENT_BUFFER)return {Error::native_failure,err};
    }
    for(UINT i=0;i<count;++i){
        const auto& item=entries[i];DeviceInfo d{};d.native_id=reinterpret_cast<std::uintptr_t>(item.hDevice);
        if(item.dwType==RIM_TYPEKEYBOARD)d.kinds=DeviceKind::keyboard;
        else if(item.dwType==RIM_TYPEMOUSE)d.kinds=DeviceKind::mouse;
        else if(item.dwType==RIM_TYPEHID)d.kinds=DeviceKind::hid;
        RID_DEVICE_INFO info{};info.cbSize=sizeof(info);UINT bytes=sizeof(info);
        if(GetRawInputDeviceInfoW(item.hDevice,RIDI_DEVICEINFO,&info,&bytes)!=UINT(-1)){
            if(item.dwType==RIM_TYPEMOUSE){d.button_count=info.mouse.dwNumberOfButtons;d.sample_rate=info.mouse.dwSampleRate;}
            else if(item.dwType==RIM_TYPEKEYBOARD){d.key_count=info.keyboard.dwNumberOfKeysTotal;d.function_key_count=info.keyboard.dwNumberOfFunctionKeys;}
            else if(item.dwType==RIM_TYPEHID){d.vendor_id=info.hid.dwVendorId;d.product_id=info.hid.dwProductId;d.usage_page=info.hid.usUsagePage;d.usage=info.hid.usUsage;d.kinds|=hid_kind(*d.usage_page,*d.usage);}
        }
        Scratch<wchar_t,256> wide;Scratch<char,512> utf8,name;UINT chars=0;
        if(GetRawInputDeviceInfoW(item.hDevice,RIDI_DEVICENAME,nullptr,&chars)!=UINT(-1)&&chars&&chars<INT_MAX){
            auto* p=wide.get(std::size_t(chars)+1);if(!p)return {Error::out_of_memory};p[chars]=0;
            if(GetRawInputDeviceInfoW(item.hDevice,RIDI_DEVICENAME,p,&chars)!=UINT(-1)){
                d.name=windows_device_name(p,name,d.name_source);
                int size=WideCharToMultiByte(CP_UTF8,0,p,-1,nullptr,0,nullptr,nullptr);
                if(size>0){auto* out=utf8.get(size);if(!out)return {Error::out_of_memory};if(WideCharToMultiByte(CP_UTF8,0,p,-1,out,size,nullptr,nullptr)>0)d.path={out,static_cast<std::size_t>(size-1)};}
            }
        }
        if(!visitor(context,d))break;
    }
    return {};
#elif defined(__linux__) && !defined(__ANDROID__)
    auto* directory=opendir("/sys/class/input");if(!directory)return {Error::native_failure,errno};
    Status result{};
    for(;;){
        errno=0;auto* ent=readdir(directory);
        if(!ent){if(errno)result={Error::native_failure,errno};break;}
        std::string_view entry(ent->d_name);if(!entry.starts_with("event")||entry.size()==5||entry.find_first_not_of("0123456789",5)!=std::string_view::npos)continue;
        DeviceInfo d{};char path[512],property[512],name[4096],dev[64];
        std::snprintf(path,sizeof(path),"/dev/input/%s",ent->d_name);d.path=path;
        std::snprintf(property,sizeof(property),"/sys/class/input/%s/device/name",ent->d_name);d.name=read_text(property,name);if(!d.name.empty())d.name_source=DeviceNameSource::system;
        std::snprintf(property,sizeof(property),"/sys/class/input/%s/device/id/vendor",ent->d_name);d.vendor_id=read_hex(property);
        std::snprintf(property,sizeof(property),"/sys/class/input/%s/device/id/product",ent->d_name);d.product_id=read_hex(property);
        std::snprintf(property,sizeof(property),"/sys/class/input/%s/dev",ent->d_name);
        if(!read_text(property,dev).empty()){
            std::snprintf(property,sizeof(property),"/run/udev/data/c%s",dev);classify_udev(property,d);
        }
        const int fd=::open(path,O_RDONLY|O_NONBLOCK|O_CLOEXEC);
        d.access=fd<0?DeviceAccess::not_readable:DeviceAccess::readable;
        if(fd>=0){classify_evdev(fd,d);::close(fd);}
        if(!visitor(context,d))break;
    }
    closedir(directory);return result;
#elif defined(TPL_MAC_INVENTORY)
    auto manager=IOHIDManagerCreate(kCFAllocatorDefault,kIOHIDOptionsTypeNone);if(!manager)return {Error::native_failure};
    IOHIDManagerSetDeviceMatching(manager,nullptr);
    auto devices=IOHIDManagerCopyDevices(manager);
    if(!devices){CFRelease(manager);return {};}
    auto count=CFSetGetCount(devices);Scratch<const void*,32> entries;
    auto* list=entries.get(static_cast<std::size_t>(count));
    if(!list){CFRelease(devices);CFRelease(manager);return {Error::out_of_memory};}
    CFSetGetValues(devices,list);
    Status result{};
    for(CFIndex i=0;i<count;++i){
        auto device=static_cast<IOHIDDeviceRef>(const_cast<void*>(list[i]));DeviceInfo d{};d.kinds=DeviceKind::hid;
        auto number=[&](CFStringRef key)->std::optional<std::uint32_t>{
            auto v=IOHIDDeviceGetProperty(device,key);std::int64_t n=0;
            if(!v||CFGetTypeID(v)!=CFNumberGetTypeID()||!CFNumberGetValue(static_cast<CFNumberRef>(v),kCFNumberSInt64Type,&n)||n<0||n>UINT32_MAX)return {};
            return static_cast<std::uint32_t>(n);
        };
        d.vendor_id=number(CFSTR("VendorID"));d.product_id=number(CFSTR("ProductID"));
        d.usage_page=number(CFSTR("PrimaryUsagePage"));d.usage=number(CFSTR("PrimaryUsage"));
        if(d.usage_page&&d.usage)d.kinds|=hid_kind(*d.usage_page,*d.usage);
        Scratch<char,512> name;
        auto v=IOHIDDeviceGetProperty(device,CFSTR("Product"));
        if(v&&CFGetTypeID(v)==CFStringGetTypeID()){
            auto str=static_cast<CFStringRef>(v);auto n=CFStringGetMaximumSizeForEncoding(CFStringGetLength(str),kCFStringEncodingUTF8);
            if(n>=0&&n<LONG_MAX){auto* buf=name.get(static_cast<std::size_t>(n)+1);if(!buf){result={Error::out_of_memory};break;}if(CFStringGetCString(str,buf,n+1,kCFStringEncodingUTF8)){d.name=buf;if(!d.name.empty())d.name_source=DeviceNameSource::hardware;}}
        }
        if(!visitor(context,d))break;
    }
    CFRelease(devices);CFRelease(manager);return result;
#elif defined(__APPLE__) && TARGET_OS_IOS
    return tpl_ios_devices(visitor,context);
#else
    (void)context;return {Error::unsupported};
#endif
}
}
