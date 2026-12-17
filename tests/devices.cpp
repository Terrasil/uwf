#include <uwf/uwf.hpp>
#include <cstdio>
#include <cstdlib>

// Check the public API without any native OS headers or physical-device assumptions.
int main() {
    using namespace uwf;
    static_assert(has_kind(DeviceKind::keyboard|DeviceKind::mouse,DeviceKind::keyboard));
    static_assert(!has_kind(DeviceKind::mouse,DeviceKind::keyboard));
    static_assert(!has_kind(DeviceKind::unknown,DeviceKind::unknown));
    if(enumerate_devices(nullptr).code!=Error::invalid_argument)return 1;
    DeviceWatch watch;
    if(watch.wait(0).error().code!=Error::not_initialized)return 4;
    auto opened=watch.open();
    if(opened){if(!watch.is_open()||watch.native_handle()<0||!watch.wait(0)||!watch.close())return 5;}
    else if(opened.code!=Error::unsupported&&opened.code!=Error::native_failure)return 6;
    unsigned count=0;
    auto status=enumerate_devices([](void* c,const DeviceInfo& d) noexcept {
        ++*static_cast<unsigned*>(c);
        if(d.path.find('\0')!=std::string_view::npos||d.name.find('\0')!=std::string_view::npos)std::abort();
        return false;
    },&count);
    if(count>1)return 2;
    if(!status){
        // Missing/unsupported inventory is valid in a sandbox or on a headless target.
        if(status.code!=Error::native_failure&&status.code!=Error::unsupported)return 3;
        std::printf("Inventory unavailable: code=%u native=%lld\n",unsigned(status.code),(long long)status.native);
        return 0;
    }
    std::printf("Inventory succeeded, early-stop callbacks=%u\n",count);
    return 0;
}
