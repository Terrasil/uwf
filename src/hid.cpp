#include <uwf/hid.hpp>
#include <cstring>
#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <hidsdi.h>
#include <hidpi.h>
#include <setupapi.h>
#elif defined(__linux__) && !defined(__ANDROID__)
#include <fcntl.h>
#include <unistd.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <linux/hidraw.h>
#include <dirent.h>
#include <cstdio>
#include <cerrno>
#elif defined(__APPLE__)
#include <TargetConditionals.h>
#if TARGET_OS_OSX
#define UWF_MAC_HID 1
#include <IOKit/hid/IOHIDLib.h>
#include <IOKit/IOKitLib.h>
#endif
#endif
namespace uwf {
Status HidDevice::open(std::string_view path) noexcept {
 if(is_open())return {Error::already_initialized};if(path.empty()||path.size()>=4096||path.find('\0')!=std::string_view::npos)return {Error::invalid_argument};
#if defined(_WIN32)
 wchar_t name[4096];int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,path.data(),static_cast<int>(path.size()),name,4095);if(!n)return {Error::invalid_argument,GetLastError()};name[n]=0;
 HANDLE h=CreateFileW(name,GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,FILE_FLAG_OVERLAPPED,nullptr);if(h==INVALID_HANDLE_VALUE)return {Error::native_failure,GetLastError()};handle_=reinterpret_cast<std::intptr_t>(h);return {};
#elif defined(__linux__) && !defined(__ANDROID__)
 char name[4096];std::memcpy(name,path.data(),path.size());name[path.size()]=0;int fd=::open(name,O_RDWR|O_NONBLOCK|O_CLOEXEC);if(fd<0)return {Error::native_failure,errno};hidraw_devinfo info{};if(ioctl(fd,HIDIOCGRAWINFO,&info)<0){auto e=errno;::close(fd);return {Error::native_failure,e};}handle_=fd;return {};
#elif defined(UWF_MAC_HID)
 char name[4096];std::memcpy(name,path.data(),path.size());name[path.size()]=0;auto service=IORegistryEntryFromPath(kIOMainPortDefault,name);if(!service)return {Error::native_failure};auto device=IOHIDDeviceCreate(kCFAllocatorDefault,service);IOObjectRelease(service);if(!device)return {Error::native_failure};auto status=IOHIDDeviceOpen(device,kIOHIDOptionsTypeNone);if(status!=kIOReturnSuccess){CFRelease(device);return {Error::native_failure,status};}handle_=reinterpret_cast<std::intptr_t>(device);return {};
#else
 return {Error::unsupported};
#endif
}
Status HidDevice::close() noexcept {if(!is_open())return {Error::not_initialized};
#if defined(_WIN32)
 auto h=reinterpret_cast<HANDLE>(handle_);handle_=-1;return CloseHandle(h)?Status{}:Status{Error::native_failure,GetLastError()};
#elif defined(__linux__) && !defined(__ANDROID__)
 auto fd=static_cast<int>(handle_);handle_=-1;return ::close(fd)==0?Status{}:Status{Error::native_failure,errno};
#elif defined(UWF_MAC_HID)
 auto device=reinterpret_cast<IOHIDDeviceRef>(handle_);handle_=-1;auto status=IOHIDDeviceClose(device,kIOHIDOptionsTypeNone);CFRelease(device);return status==kIOReturnSuccess?Status{}:Status{Error::native_failure,status};
#else
 return {Error::unsupported};
#endif
}
namespace {
#if defined(_WIN32)
Result<std::size_t> transfer(HANDLE h,void* data,std::size_t size,std::uint32_t timeout,bool writing) noexcept {if(size>MAXDWORD)return std::unexpected(Status{Error::invalid_argument});OVERLAPPED o{};o.hEvent=CreateEventW(nullptr,TRUE,FALSE,nullptr);if(!o.hEvent)return std::unexpected(Status{Error::native_failure,GetLastError()});DWORD count=0;BOOL ok=writing?WriteFile(h,data,static_cast<DWORD>(size),&count,&o):ReadFile(h,data,static_cast<DWORD>(size),&count,&o);DWORD error=ok?ERROR_SUCCESS:GetLastError();if(error==ERROR_IO_PENDING){auto wait=WaitForSingleObject(o.hEvent,timeout);if(wait==WAIT_OBJECT_0){ok=GetOverlappedResult(h,&o,&count,FALSE);error=ok?ERROR_SUCCESS:GetLastError();}else{auto wait_error=wait==WAIT_TIMEOUT?ERROR_TIMEOUT:GetLastError();CancelIoEx(h,&o);ok=GetOverlappedResult(h,&o,&count,TRUE);error=ok?ERROR_SUCCESS:wait_error;}}CloseHandle(o.hEvent);if(error==ERROR_TIMEOUT)return std::size_t{0};if(error!=ERROR_SUCCESS)return std::unexpected(Status{Error::native_failure,error});return count;}
#elif defined(__linux__) && !defined(__ANDROID__)
Result<std::size_t> transfer(int fd,void* data,std::size_t size,std::uint32_t timeout,bool writing) noexcept {if(timeout){pollfd f{fd,static_cast<short>(writing?POLLOUT:POLLIN),0};int n;do{n=::poll(&f,1,timeout>INT32_MAX?INT32_MAX:static_cast<int>(timeout));}while(n<0&&errno==EINTR);if(n==0)return std::size_t{0};if(n<0)return std::unexpected(Status{Error::native_failure,errno});}ssize_t n=writing?::write(fd,data,size) : ::read(fd,data,size);if(n<0){if(errno==EAGAIN||errno==EWOULDBLOCK)return std::size_t{0};return std::unexpected(Status{Error::native_failure,errno});}return static_cast<std::size_t>(n);}
#elif defined(UWF_MAC_HID)
// Report buffers follow the convention that byte zero is the report ID. For
// unnumbered reports use zero and the payload begins at byte one.
Result<std::size_t> apple_read(std::intptr_t handle,std::span<std::byte> data,IOHIDReportType type) noexcept {if(data.size()<2)return std::unexpected(Status{Error::invalid_argument});auto id=std::to_integer<std::uint8_t>(data[0]);CFIndex n=static_cast<CFIndex>(data.size()-1);auto status=IOHIDDeviceGetReport(reinterpret_cast<IOHIDDeviceRef>(handle),type,id,reinterpret_cast<uint8_t*>(data.data()+1),&n);if(status!=kIOReturnSuccess)return std::unexpected(Status{Error::native_failure,status});return static_cast<std::size_t>(n)+1;}
Status apple_write(std::intptr_t handle,std::span<const std::byte> data,IOHIDReportType type) noexcept {if(data.size()<2)return {Error::invalid_argument};auto id=std::to_integer<std::uint8_t>(data[0]);auto status=IOHIDDeviceSetReport(reinterpret_cast<IOHIDDeviceRef>(handle),type,id,reinterpret_cast<const uint8_t*>(data.data()+1),static_cast<CFIndex>(data.size()-1));return status==kIOReturnSuccess?Status{}:Status{Error::native_failure,status};}
#endif
}
Result<std::size_t> HidDevice::read(std::span<std::byte> data,std::uint32_t timeout) noexcept {if(!is_open())return std::unexpected(Status{Error::not_initialized});if(data.empty())return std::unexpected(Status{Error::invalid_argument});
#if defined(_WIN32)
 return transfer(reinterpret_cast<HANDLE>(handle_),data.data(),data.size(),timeout,false);
#elif defined(__linux__) && !defined(__ANDROID__)
 return transfer(static_cast<int>(handle_),data.data(),data.size(),timeout,false);
#elif defined(UWF_MAC_HID)
 (void)timeout;return std::unexpected(Status{Error::unsupported}); // asynchronous input reports require a run-loop/dispatch callback
#else
 return std::unexpected(Status{Error::unsupported});
#endif
}
Result<std::size_t> HidDevice::write(std::span<const std::byte> data,std::uint32_t timeout) noexcept {if(!is_open())return std::unexpected(Status{Error::not_initialized});if(data.empty())return std::unexpected(Status{Error::invalid_argument});
#if defined(_WIN32)
 return transfer(reinterpret_cast<HANDLE>(handle_),const_cast<std::byte*>(data.data()),data.size(),timeout,true);
#elif defined(__linux__) && !defined(__ANDROID__)
 return transfer(static_cast<int>(handle_),const_cast<std::byte*>(data.data()),data.size(),timeout,true);
#elif defined(UWF_MAC_HID)
 if(timeout)return std::unexpected(Status{Error::unsupported});auto status=apple_write(handle_,data,kIOHIDReportTypeOutput);return status?Result<std::size_t>{data.size()}:std::unexpected(status);
#else
 return std::unexpected(Status{Error::unsupported});
#endif
}
Result<std::size_t> HidDevice::get_feature(std::span<std::byte> data) noexcept {if(!is_open())return std::unexpected(Status{Error::not_initialized});if(data.empty()||data.size()>4096)return std::unexpected(Status{Error::invalid_argument});
#if defined(_WIN32)
 if(!HidD_GetFeature(reinterpret_cast<HANDLE>(handle_),data.data(),static_cast<ULONG>(data.size())))return std::unexpected(Status{Error::native_failure,GetLastError()});return data.size();
#elif defined(__linux__) && !defined(__ANDROID__)
 int r=ioctl(static_cast<int>(handle_),HIDIOCGFEATURE(data.size()),data.data());if(r<0)return std::unexpected(Status{Error::native_failure,errno});return static_cast<std::size_t>(r);
#elif defined(UWF_MAC_HID)
 return apple_read(handle_,data,kIOHIDReportTypeFeature);
#else
 return std::unexpected(Status{Error::unsupported});
#endif
}
Status HidDevice::set_feature(std::span<const std::byte> data) noexcept {if(!is_open())return {Error::not_initialized};if(data.empty()||data.size()>4096)return {Error::invalid_argument};
#if defined(_WIN32)
 return HidD_SetFeature(reinterpret_cast<HANDLE>(handle_),const_cast<std::byte*>(data.data()),static_cast<ULONG>(data.size()))?Status{}:Status{Error::native_failure,GetLastError()};
#elif defined(__linux__) && !defined(__ANDROID__)
 return ioctl(static_cast<int>(handle_),HIDIOCSFEATURE(data.size()),data.data())<0?Status{Error::native_failure,errno}:Status{};
#elif defined(UWF_MAC_HID)
 return apple_write(handle_,data,kIOHIDReportTypeFeature);
#else
 return {Error::unsupported};
#endif
}
Status enumerate_hid(HidVisitor visitor,void* context) noexcept {if(!visitor)return {Error::invalid_argument};
#if defined(__linux__) && !defined(__ANDROID__)
 auto* dir=opendir("/dev");if(!dir)return {Error::native_failure,errno};while(auto* e=readdir(dir)){if(std::strncmp(e->d_name,"hidraw",6)!=0)continue;char path[512];auto n=std::snprintf(path,sizeof(path),"/dev/%s",e->d_name);if(n>0&&static_cast<std::size_t>(n)<sizeof(path)&&!visitor(context,{path,static_cast<std::size_t>(n)}))break;}closedir(dir);return {};
#elif defined(_WIN32)
 GUID guid{};HidD_GetHidGuid(&guid);HDEVINFO info=SetupDiGetClassDevsW(&guid,nullptr,nullptr,DIGCF_DEVICEINTERFACE|DIGCF_PRESENT);if(info==INVALID_HANDLE_VALUE)return {Error::native_failure,GetLastError()};Status status{};for(DWORD i=0;;++i){SP_DEVICE_INTERFACE_DATA iface{};iface.cbSize=sizeof(iface);if(!SetupDiEnumDeviceInterfaces(info,nullptr,&guid,i,&iface)){auto e=GetLastError();if(e!=ERROR_NO_MORE_ITEMS)status={Error::native_failure,e};break;}DWORD bytes=0;SetupDiGetDeviceInterfaceDetailW(info,&iface,nullptr,0,&bytes,nullptr);if(!bytes){status={Error::native_failure,GetLastError()};break;}auto* mem=new(std::nothrow) std::byte[bytes];if(!mem){status={Error::out_of_memory};break;}auto* detail=reinterpret_cast<SP_DEVICE_INTERFACE_DETAIL_DATA_W*>(mem);detail->cbSize=sizeof(*detail);if(!SetupDiGetDeviceInterfaceDetailW(info,&iface,detail,bytes,nullptr,nullptr)){status={Error::native_failure,GetLastError()};delete[] mem;break;}int n=WideCharToMultiByte(CP_UTF8,0,detail->DevicePath,-1,nullptr,0,nullptr,nullptr);if(n<=0){status={Error::native_failure,GetLastError()};delete[] mem;break;}auto* path=new(std::nothrow) char[n];if(!path){delete[] mem;status={Error::out_of_memory};break;}if(!WideCharToMultiByte(CP_UTF8,0,detail->DevicePath,-1,path,n,nullptr,nullptr)){status={Error::native_failure,GetLastError()};delete[] path;delete[] mem;break;}bool next=visitor(context,{path,static_cast<std::size_t>(n-1)});delete[] path;delete[] mem;if(!next)break;}SetupDiDestroyDeviceInfoList(info);return status;
#elif defined(UWF_MAC_HID)
 auto manager=IOHIDManagerCreate(kCFAllocatorDefault,kIOHIDOptionsTypeNone);if(!manager)return {Error::native_failure};IOHIDManagerSetDeviceMatching(manager,nullptr);auto devices=IOHIDManagerCopyDevices(manager);if(devices){struct VisitorContext{HidVisitor visitor;void* context;bool keep=true;};VisitorContext v{visitor,context};CFSetApplyFunction(devices,[](const void* item,void* context){auto& v=*static_cast<VisitorContext*>(context);if(!v.keep)return;io_string_t path{};auto service=IOHIDDeviceGetService(static_cast<IOHIDDeviceRef>(const_cast<void*>(item)));if(service&&IORegistryEntryGetPath(service,kIOServicePlane,path)==KERN_SUCCESS)v.keep=v.visitor(v.context,path);},&v);CFRelease(devices);}CFRelease(manager);return {};
#else
 (void)context;return {Error::unsupported};
#endif
}

}

namespace uwf {
Result<HidInfo> HidDevice::info() const noexcept {if(!is_open())return std::unexpected(Status{Error::not_initialized});HidInfo info{};
#if defined(_WIN32)
 auto h=reinterpret_cast<HANDLE>(handle_);HIDD_ATTRIBUTES attrs{};attrs.Size=sizeof(attrs);if(!HidD_GetAttributes(h,&attrs))return std::unexpected(Status{Error::native_failure,GetLastError()});info.vendor_id=attrs.VendorID;info.product_id=attrs.ProductID;info.version=attrs.VersionNumber;PHIDP_PREPARSED_DATA pp{};if(HidD_GetPreparsedData(h,&pp)){HIDP_CAPS caps{};if(HidP_GetCaps(pp,&caps)==HIDP_STATUS_SUCCESS){info.usage_page=caps.UsagePage;info.usage=caps.Usage;info.input_report_bytes=caps.InputReportByteLength;info.output_report_bytes=caps.OutputReportByteLength;info.feature_report_bytes=caps.FeatureReportByteLength;}HidD_FreePreparsedData(pp);}return info;
#elif defined(__linux__) && !defined(__ANDROID__)
 auto fd=static_cast<int>(handle_);hidraw_devinfo raw{};if(ioctl(fd,HIDIOCGRAWINFO,&raw)<0)return std::unexpected(Status{Error::native_failure,errno});info.vendor_id=static_cast<uint16_t>(raw.vendor);info.product_id=static_cast<uint16_t>(raw.product);info.bus=raw.bustype;int n=0;if(ioctl(fd,HIDIOCGRDESCSIZE,&n)==0&&n>=0)info.descriptor_bytes=n;return info;
#elif defined(UWF_MAC_HID)
 auto device=reinterpret_cast<IOHIDDeviceRef>(handle_);auto number=[&](CFStringRef key){int value=0;auto v=IOHIDDeviceGetProperty(device,key);if(v&&CFGetTypeID(v)==CFNumberGetTypeID())CFNumberGetValue(static_cast<CFNumberRef>(v),kCFNumberIntType,&value);return value;};info.vendor_id=static_cast<uint16_t>(number(CFSTR("VendorID")));info.product_id=static_cast<uint16_t>(number(CFSTR("ProductID")));info.version=static_cast<uint16_t>(number(CFSTR("VersionNumber")));info.usage_page=static_cast<uint16_t>(number(CFSTR("PrimaryUsagePage")));info.usage=static_cast<uint16_t>(number(CFSTR("PrimaryUsage")));return info;
#else
 return std::unexpected(Status{Error::unsupported});
#endif
}
Result<std::size_t> HidDevice::report_descriptor(std::span<std::byte> destination) const noexcept {if(!is_open())return std::unexpected(Status{Error::not_initialized});
#if defined(__linux__) && !defined(__ANDROID__)
 auto fd=static_cast<int>(handle_);int n=0;if(ioctl(fd,HIDIOCGRDESCSIZE,&n)<0)return std::unexpected(Status{Error::native_failure,errno});if(n<0||n>HID_MAX_DESCRIPTOR_SIZE)return std::unexpected(Status{Error::native_failure});if(destination.empty())return static_cast<std::size_t>(n);if(destination.size()<static_cast<std::size_t>(n))return std::unexpected(Status{Error::buffer_too_small,n});hidraw_report_descriptor descriptor{};descriptor.size=n;if(ioctl(fd,HIDIOCGRDESC,&descriptor)<0)return std::unexpected(Status{Error::native_failure,errno});if(descriptor.size>destination.size()||descriptor.size>HID_MAX_DESCRIPTOR_SIZE)return std::unexpected(Status{Error::native_failure});std::memcpy(destination.data(),descriptor.value,descriptor.size);return static_cast<std::size_t>(descriptor.size);
#else
 (void)destination;return std::unexpected(Status{Error::unsupported});
#endif
}
}
