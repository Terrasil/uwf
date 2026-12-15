#include <tpl/gamepad.hpp>
#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <xinput.h>
#elif defined(__linux__) && !defined(__ANDROID__)
#include <linux/input.h>
#include <sys/ioctl.h>
#include <fcntl.h>
#include <unistd.h>
#include <dirent.h>
#include <cerrno>
#include <cstring>
#include <cstdio>
#elif defined(__APPLE__)
extern "C" std::uint32_t tpl_apple_pad_count() noexcept;
extern "C" tpl::Result<tpl::GamepadState> tpl_apple_pad_read(std::uint32_t) noexcept;
#endif
namespace tpl {
#if defined(__linux__) && !defined(__ANDROID__)
namespace {
struct Pad {int fd=-1, effect=-1; char name[256]{}; bool writable{};GamepadState state{};};
struct Pads {detail::Buffer<Pad,4> slots;};
template<std::size_t N> bool bit(const std::array<unsigned long,N>& a,unsigned k){constexpr unsigned bits=sizeof(unsigned long)*8;return k/bits<N&&(a[k/bits]&(1ul<<(k%bits)));}
constexpr unsigned key_words=(KEY_MAX+1+sizeof(unsigned long)*8-1)/(sizeof(unsigned long)*8);
using Keys=std::array<unsigned long,key_words>;
struct Axis {int min{},max{},value{};bool valid{};};
Axis axis(int fd,unsigned code){input_absinfo info{};if(ioctl(fd,EVIOCGABS(code),&info)<0||info.maximum<=info.minimum)return {};return {info.minimum,info.maximum,info.value,true};}
std::int16_t signed_axis(Axis a,bool invert=false){if(!a.valid)return 0;auto v=std::clamp<std::int64_t>(a.value,a.min,a.max);auto center=(std::int64_t(a.min)+a.max+1)/2;std::int64_t s=v>=center?(v-center)*32767/std::max<std::int64_t>(1,a.max-center):(v-center)*32768/std::max<std::int64_t>(1,center-a.min);if(invert)s=std::clamp<std::int64_t>(-s,-32768,32767);return static_cast<std::int16_t>(s);}
std::uint8_t trigger(Axis a){if(!a.valid)return 0;return static_cast<std::uint8_t>((std::clamp<std::int64_t>(a.value,a.min,a.max)-a.min)*255/(std::int64_t(a.max)-a.min));}
void close_pad(Pad& p){if(p.fd>=0){if(p.effect>=0)ioctl(p.fd,EVIOCRMFF,p.effect);::close(p.fd);}p.fd=-1;p.effect=-1;p.state={};}
Result<GamepadState> sample(Pad& p){if(p.fd<0)return GamepadState{};
 // Consume pending evdev input before snapshotting. No axis ioctls for unchanged devices.
 input_event events[64];bool changed=!p.state.connected;
 for(unsigned batch=0;batch<8;++batch){auto bytes=::read(p.fd,events,sizeof events);if(bytes>0){changed=true; if(bytes<static_cast<ssize_t>(sizeof events))break;continue;}if(bytes==0){close_pad(p);return GamepadState{};}if(errno==EINTR)continue;if(errno==EAGAIN||errno==EWOULDBLOCK)break;if(errno==ENODEV||errno==EIO||errno==ENXIO){close_pad(p);return GamepadState{};}return std::unexpected(Status{Error::native_failure,errno});}
 if(!changed)return p.state;
 Keys k{};if(ioctl(p.fd,EVIOCGKEY(sizeof(k)),k.data())<0){auto e=errno;if(e==ENODEV||e==EIO||e==ENXIO){close_pad(p);return GamepadState{};}return std::unexpected(Status{Error::native_failure,e});}
 // Query kernel state, including initial held inputs; avoid lost edges after evdev queue overflow.
 GamepadState s{};s.connected=true;auto add=[&](unsigned key,PadButton b){if(bit(k,key))s.buttons|=static_cast<std::uint32_t>(b);};
 add(BTN_SOUTH,PadButton::a);add(BTN_EAST,PadButton::b);add(BTN_WEST,PadButton::x);add(BTN_NORTH,PadButton::y);add(BTN_TL,PadButton::left_shoulder);add(BTN_TR,PadButton::right_shoulder);add(BTN_SELECT,PadButton::back);add(BTN_START,PadButton::start);add(BTN_THUMBL,PadButton::left_stick);add(BTN_THUMBR,PadButton::right_stick);add(BTN_C,PadButton::c);add(BTN_Z,PadButton::z);add(BTN_MODE,PadButton::guide);add(BTN_TL2,PadButton::left_trigger_button);add(BTN_TR2,PadButton::right_trigger_button);add(BTN_DPAD_UP,PadButton::up);add(BTN_DPAD_DOWN,PadButton::down);add(BTN_DPAD_LEFT,PadButton::left);add(BTN_DPAD_RIGHT,PadButton::right);
 auto hx=axis(p.fd,ABS_HAT0X),hy=axis(p.fd,ABS_HAT0Y);if(hx.valid&&hx.value<0)s.buttons|=4;if(hx.valid&&hx.value>0)s.buttons|=8;if(hy.valid&&hy.value<0)s.buttons|=1;if(hy.valid&&hy.value>0)s.buttons|=2;
 s.lx=signed_axis(axis(p.fd,ABS_X));s.ly=signed_axis(axis(p.fd,ABS_Y),true);s.rx=signed_axis(axis(p.fd,ABS_RX));s.ry=signed_axis(axis(p.fd,ABS_RY),true);s.lt=trigger(axis(p.fd,ABS_Z));s.rt=trigger(axis(p.fd,ABS_RZ));if(bit(k,BTN_TL2))s.lt=255;if(bit(k,BTN_TR2))s.rt=255;
 s.packet=p.state.packet+(!p.state.connected||s.buttons!=p.state.buttons||s.lx!=p.state.lx||s.ly!=p.state.ly||s.rx!=p.state.rx||s.ry!=p.state.ry||s.lt!=p.state.lt||s.rt!=p.state.rt);p.state=s;
 return s;
}
}
#endif
Status Gamepads::init_provider(void* ctx,std::uint32_t(*count_fn)(void*) noexcept,Result<GamepadState>(*read_fn)(void*,std::uint32_t) noexcept,Status(*rumble_fn)(void*,std::uint32_t,std::uint16_t,std::uint16_t) noexcept) noexcept {if(initialized_)return {Error::already_initialized};if(!count_fn||!read_fn)return {Error::invalid_argument};provider_={ctx,count_fn,read_fn,rumble_fn};initialized_=true;return {};}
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
 return tpl_apple_pad_count();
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
 return tpl_apple_pad_read(index);
#else
 return std::unexpected(Status{Error::unsupported});
#endif
}
Result<std::size_t> Gamepads::raw_buttons(std::uint32_t index,std::span<NativeButton> out) const noexcept {
 if(!initialized_)return std::unexpected(Status{Error::not_initialized});if(index>=count())return std::unexpected(Status{Error::invalid_argument});if(provider_.count)return std::unexpected(Status{Error::unsupported});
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
