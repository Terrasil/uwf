#include <uwf/gamepad.hpp>
#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <xinput.h>
#elif defined(__linux__) && !defined(__ANDROID__)
#include <linux/input.h>
#include "evdev_pad.hpp"
#include <sys/ioctl.h>
#include <fcntl.h>
#include <unistd.h>
#include <dirent.h>
#include <cerrno>
#include <cstring>
#include <cstdio>
#elif defined(__APPLE__)
extern "C" std::uint32_t uwf_apple_pad_count() noexcept;
extern "C" uwf::Result<uwf::GamepadState> uwf_apple_pad_read(std::uint32_t) noexcept;
#endif
namespace uwf {
#if defined(__linux__) && !defined(__ANDROID__)
namespace {
struct Pad {int fd=-1, effect=-1; char name[256]{}; bool writable{};detail::EvdevPadState decoder{};};
struct Pads {detail::Buffer<Pad,4> slots;};
template<std::size_t N> bool bit(const std::array<unsigned long,N>& a,unsigned k){constexpr unsigned bits=sizeof(unsigned long)*8;return k/bits<N&&(a[k/bits]&(1ul<<(k%bits)));}
constexpr unsigned key_words=(KEY_MAX+1+sizeof(unsigned long)*8-1)/(sizeof(unsigned long)*8);
using Keys=std::array<unsigned long,key_words>;
constexpr unsigned abs_words=(ABS_MAX+1+sizeof(unsigned long)*8-1)/(sizeof(unsigned long)*8);
using Axes=std::array<unsigned long,abs_words>;
bool disconnected(int error) noexcept{return error==ENODEV||error==EIO||error==ENXIO;}
void close_pad(Pad& p){if(p.fd>=0){if(p.effect>=0)ioctl(p.fd,EVIOCRMFF,p.effect);::close(p.fd);}p.fd=-1;p.effect=-1;p.decoder={};}
Status resynchronize(Pad& p) noexcept {
    Keys k{};Axes caps{};
    if(ioctl(p.fd,EVIOCGKEY(sizeof(k)),k.data())<0||ioctl(p.fd,EVIOCGBIT(EV_ABS,sizeof(caps)),caps.data())<0)return {Error::native_failure,errno};
    std::array<detail::EvdevAxis,8> axes{};
    for(std::size_t i=0;i<axes.size();++i){auto code=detail::evdev_axes[i];if(!bit(caps,code))continue;input_absinfo a{};
        if(ioctl(p.fd,EVIOCGABS(code),&a)<0)return {Error::native_failure,errno};
        axes[i]={a.minimum,a.maximum,a.value,a.maximum>a.minimum};
    }
    std::uint32_t digital=0;for(unsigned i=BTN_MISC;i<=KEY_MAX;++i)if(bit(k,i))digital|=detail::evdev_button(i);
    p.decoder.snapshot(axes,digital);return {};
}
Result<GamepadState> sample(Pad& p){
    if(p.fd<0)return GamepadState{};
    input_event events[64];bool drained=false;
    for(unsigned batch=0;batch<8;++batch){
        auto bytes=::read(p.fd,events,sizeof events);
        if(bytes>0){
            if(bytes%sizeof(input_event))return std::unexpected(Status{Error::native_failure});
            auto n=static_cast<std::size_t>(bytes)/sizeof(input_event);
            for(std::size_t i=0;i<n;++i)p.decoder.event(events[i].type,events[i].code,events[i].value);
            // A recovery requires reaching EAGAIN before querying kernel state.
            if(bytes<static_cast<ssize_t>(sizeof events)&&!p.decoder.recovery_needed())break;
            continue;
        }
        if(bytes==0){close_pad(p);return GamepadState{};}
        auto error=errno;if(error==EINTR)continue;
        if(error==EAGAIN||error==EWOULDBLOCK){drained=true;break;}
        if(disconnected(error)){close_pad(p);return GamepadState{};}
        return std::unexpected(Status{Error::native_failure,error});
    }
    if(p.decoder.recovery_needed()){
        if(!drained||!p.decoder.can_resynchronize())return std::unexpected(Status{Error::not_ready});
        if(auto s=resynchronize(p);!s){if(disconnected(static_cast<int>(s.native))){close_pad(p);return GamepadState{};}return std::unexpected(s);}
    }
    return p.decoder.state();
}
}
#endif
Status Gamepads::init_provider(void* ctx,std::uint32_t(*count_fn)(void*) noexcept,Result<GamepadState>(*read_fn)(void*,std::uint32_t) noexcept,Status(*rumble_fn)(void*,std::uint32_t,std::uint16_t,std::uint16_t) noexcept,Result<std::size_t>(*raw_fn)(void*,std::uint32_t,std::span<NativeButton>) noexcept) noexcept {if(initialized_)return {Error::already_initialized};if(!count_fn||!read_fn)return {Error::invalid_argument};provider_={ctx,count_fn,read_fn,rumble_fn,raw_fn};initialized_=true;return {};}
Status Gamepads::init() noexcept {if(initialized_)return {Error::already_initialized};
#if defined(_WIN32)||defined(__APPLE__)
 initialized_=true;return {};
#elif defined(__linux__) && !defined(__ANDROID__)
 native_=new(std::nothrow) Pads;if(!native_)return {Error::out_of_memory};initialized_=true;auto s=refresh();if(!s)shutdown();return s;
#else
 return {Error::unsupported};
#endif
}
void Gamepads::shutdown() noexcept {
#if defined(__linux__) && !defined(__ANDROID__)
 if(native_){auto* p=static_cast<Pads*>(native_);for(auto& x:p->slots.view())close_pad(x);delete p;}
#endif
 native_=nullptr;provider_={};initialized_=false;
}
Status Gamepads::refresh() noexcept {if(!initialized_)return {Error::not_initialized};if(provider_.count)return {};
#if defined(__linux__) && !defined(__ANDROID__)
 auto& slots=static_cast<Pads*>(native_)->slots;for(auto& p:slots.view())if(p.fd>=0){input_id id{};if(ioctl(p.fd,EVIOCGID,&id)<0)close_pad(p);}auto* dir=opendir("/dev/input");if(!dir){if(errno==ENOENT)return {};return {Error::native_failure,errno};}Status status{};
 while(auto* entry=readdir(dir)){if(std::strncmp(entry->d_name,"event",5)!=0)continue;char path[256];auto n=std::snprintf(path,sizeof(path),"/dev/input/%s",entry->d_name);if(n<0||static_cast<std::size_t>(n)>=sizeof(path))continue;Pad* existing=nullptr;for(auto& p:slots.view())if(std::strcmp(p.name,path)==0){existing=&p;break;}if(existing&&existing->fd>=0)continue;
 int fd=::open(path,O_RDWR|O_NONBLOCK|O_CLOEXEC);bool writable=fd>=0;if(fd<0)fd=::open(path,O_RDONLY|O_NONBLOCK|O_CLOEXEC);if(fd<0)continue;Keys k{};if(ioctl(fd,EVIOCGBIT(EV_KEY,sizeof(k)),k.data())<0||!bit(k,BTN_GAMEPAD)){::close(fd);continue;}
 Pad p{};p.fd=fd;p.writable=writable;std::memcpy(p.name,path,n+1);if(existing)*existing=p;else if(!slots.push(p)){::close(fd);status={Error::out_of_memory};break;}}
 closedir(dir);return status;
#else
 return {};
#endif
}
std::uint32_t Gamepads::count() const noexcept {if(!initialized_)return 0;if(provider_.count)return provider_.count(provider_.context);
#if defined(_WIN32)
 return slot_count;
#elif defined(__linux__) && !defined(__ANDROID__)
 return static_cast<std::uint32_t>(static_cast<Pads*>(native_)->slots.size());
#elif defined(__APPLE__)
 return uwf_apple_pad_count();
#else
 return 0;
#endif
}
Result<GamepadState> Gamepads::read(std::uint32_t index) const noexcept {if(!initialized_)return std::unexpected(Status{Error::not_initialized});if(index>=count())return std::unexpected(Status{Error::invalid_argument});if(provider_.read)return provider_.read(provider_.context,index);
#if defined(_WIN32)
 XINPUT_STATE s{};auto result=XInputGetState(index,&s);if(result==ERROR_DEVICE_NOT_CONNECTED)return GamepadState{};if(result!=ERROR_SUCCESS)return std::unexpected(Status{Error::native_failure,result});const auto& g=s.Gamepad;return GamepadState{true,static_cast<std::uint32_t>(g.wButtons & 0xF3FFu),g.sThumbLX,g.sThumbLY,g.sThumbRX,g.sThumbRY,g.bLeftTrigger,g.bRightTrigger,s.dwPacketNumber};
#elif defined(__linux__) && !defined(__ANDROID__)
 return sample(static_cast<Pads*>(native_)->slots[index]);
#elif defined(__APPLE__)
 return uwf_apple_pad_read(index);
#else
 return std::unexpected(Status{Error::unsupported});
#endif
}
Result<std::size_t> Gamepads::raw_buttons(std::uint32_t index,std::span<NativeButton> out) const noexcept {
 if(!initialized_)return std::unexpected(Status{Error::not_initialized});if(index>=count())return std::unexpected(Status{Error::invalid_argument});if(provider_.count)return provider_.raw_buttons?provider_.raw_buttons(provider_.context,index,out):Result<std::size_t>{std::unexpected(Status{Error::unsupported})};
#if defined(__linux__) && !defined(__ANDROID__)
 auto& p=static_cast<Pads*>(native_)->slots[index];if(p.fd<0)return std::unexpected(Status{Error::not_ready});Keys caps{},held{};if(ioctl(p.fd,EVIOCGBIT(EV_KEY,sizeof(caps)),caps.data())<0)return std::unexpected(Status{Error::native_failure,errno});std::size_t n=0;for(unsigned k=0;k<=KEY_MAX;++k)n+=bit(caps,k);if(out.empty())return n;if(out.size()<n)return std::unexpected(Status{Error::buffer_too_small,static_cast<std::int64_t>(n)});if(ioctl(p.fd,EVIOCGKEY(sizeof(held)),held.data())<0)return std::unexpected(Status{Error::native_failure,errno});n=0;for(unsigned k=0;k<=KEY_MAX;++k)if(bit(caps,k))out[n++]={k,bit(held,k)};return n;
#elif defined(_WIN32)
 auto s=read(index);if(!s)return std::unexpected(s.error());if(!s->connected)return std::unexpected(Status{Error::not_ready});constexpr std::uint32_t codes[]={1,2,4,8,16,32,64,128,256,512,4096,8192,16384,32768};constexpr auto n=std::size(codes);if(out.empty())return n;if(out.size()<n)return std::unexpected(Status{Error::buffer_too_small,static_cast<std::int64_t>(n)});for(std::size_t i=0;i<n;++i)out[i]={codes[i],bool(s->buttons&codes[i])};return n;
#else
 (void)out;return std::unexpected(Status{Error::unsupported});
#endif
}
Status Gamepads::rumble(std::uint32_t index,std::uint16_t low,std::uint16_t high) const noexcept {if(!initialized_)return {Error::not_initialized};if(index>=count())return {Error::invalid_argument};if(provider_.count)return provider_.rumble?provider_.rumble(provider_.context,index,low,high):Status{Error::unsupported};
#if defined(_WIN32)
 XINPUT_VIBRATION v{low,high};const auto result=XInputSetState(index,&v);return result==ERROR_SUCCESS?Status{}:Status{Error::native_failure,result};
#elif defined(__linux__) && !defined(__ANDROID__)
 auto& p=static_cast<Pads*>(native_)->slots[index];if(p.fd<0||!p.writable)return {Error::unsupported};if((low||high)){ff_effect effect{};effect.type=FF_RUMBLE;effect.id=p.effect;effect.u.rumble.strong_magnitude=low;effect.u.rumble.weak_magnitude=high;effect.replay.length=60000;if(ioctl(p.fd,EVIOCSFF,&effect)<0)return {Error::native_failure,errno};p.effect=effect.id;}if(p.effect<0)return {};input_event e{};e.type=EV_FF;e.code=p.effect;e.value=(low||high)?1:0;return ::write(p.fd,&e,sizeof(e))==sizeof(e)?Status{}:Status{Error::native_failure,errno};
#else
 return {Error::unsupported};
#endif
}
}
