#include <tpl/virtual_joystick.hpp>
#if defined(__linux__) && !defined(__ANDROID__)
#include <linux/input.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <cerrno>
#include <cstring>
#include <climits>
#endif
namespace tpl {
#if defined(__linux__) && !defined(__ANDROID__)
namespace {
constexpr unsigned bits=sizeof(unsigned long)*CHAR_BIT;
using KeyBits=std::array<unsigned long,(KEY_MAX+bits)/bits>;using AxisBits=std::array<unsigned long,(ABS_MAX+bits)/bits>;
template<std::size_t N>bool bit(const std::array<unsigned long,N>& a,unsigned k)noexcept{return k/bits<N&&(a[k/bits]&(1ul<<(k%bits)));}
Status last() noexcept{return {Error::native_failure,errno};}
}
#endif
Status Joystick::open(std::string_view path) noexcept {
    if(is_open())return {Error::already_initialized};if(path.empty()||path.find('\0')!=std::string_view::npos)return {Error::invalid_argument};
#if defined(__linux__) && !defined(__ANDROID__)
    char local[512];auto* p=path.size()<sizeof(local)?local:new(std::nothrow) char[path.size()+1];if(!p)return {Error::out_of_memory};std::memcpy(p,path.data(),path.size());p[path.size()]=0;int fd=::open(p,O_RDONLY|O_NONBLOCK|O_CLOEXEC);if(p!=local)delete[] p;if(fd<0)return last();KeyBits keys{};AxisBits axes{};
    if(ioctl(fd,EVIOCGBIT(EV_KEY,sizeof(keys)),keys.data())<0||ioctl(fd,EVIOCGBIT(EV_ABS,sizeof(axes)),axes.data())<0){auto s=last();::close(fd);return s;}
    // Accept joystick/gamepad/wheel capability, not a generic keyboard or mouse.
    bool joystick=false;for(unsigned k=BTN_JOYSTICK;k<BTN_DIGI;++k)joystick|=bit(keys,k);joystick|=bit(keys,BTN_WHEEL)||bit(axes,ABS_WHEEL)||bit(axes,ABS_GAS)||bit(axes,ABS_BRAKE);
    if(!joystick){::close(fd);return {Error::unsupported};}native_=fd;return {};
#else
    return {Error::unsupported};
#endif
}
Status Joystick::open(VirtualJoystick& source) noexcept {if(is_open())return {Error::already_initialized};if(!source.attached())return {Error::not_ready};virtual_=&source;return {};}
Status Joystick::close() noexcept {if(!is_open())return {Error::not_initialized};if(virtual_){virtual_=nullptr;return {};}
#if defined(__linux__) && !defined(__ANDROID__)
    auto fd=static_cast<int>(native_);native_=-1;return ::close(fd)==0?Status{}:last();
#else
    return {Error::unsupported};
#endif
}
Result<JoystickInfo> Joystick::info() const noexcept {if(!is_open())return std::unexpected(Status{Error::not_initialized});if(virtual_)return virtual_->info();
#if defined(__linux__) && !defined(__ANDROID__)
    auto a=axes();if(!a)return std::unexpected(a.error());auto b=buttons();if(!b)return std::unexpected(b.error());JoystickInfo i{static_cast<std::uint32_t>(*a),static_cast<std::uint32_t>(*b)};input_id id{};if(ioctl(static_cast<int>(native_),EVIOCGID,&id)==0){i.vendor_id=id.vendor;i.product_id=id.product;}return i;
#else
    return std::unexpected(Status{Error::unsupported});
#endif
}
Result<std::size_t> Joystick::axes(std::span<JoystickAxis> out) const noexcept {if(!is_open())return std::unexpected(Status{Error::not_initialized});if(virtual_)return virtual_->axes(out);
#if defined(__linux__) && !defined(__ANDROID__)
    auto fd=static_cast<int>(native_);AxisBits bits_{};if(ioctl(fd,EVIOCGBIT(EV_ABS,sizeof(bits_)),bits_.data())<0)return std::unexpected(last());std::size_t n=0;for(unsigned k=0;k<=ABS_MAX;++k)n+=bit(bits_,k);if(out.empty())return n;if(out.size()<n)return std::unexpected(Status{Error::buffer_too_small,static_cast<std::int64_t>(n)});n=0;for(unsigned k=0;k<=ABS_MAX;++k)if(bit(bits_,k)){input_absinfo a{};if(ioctl(fd,EVIOCGABS(k),&a)<0)return std::unexpected(last());out[n++]={k,a.minimum,a.maximum,a.value,a.flat,a.fuzz};}return n;
#else
    (void)out;return std::unexpected(Status{Error::unsupported});
#endif
}
Result<std::size_t> Joystick::buttons(std::span<JoystickButton> out) const noexcept {if(!is_open())return std::unexpected(Status{Error::not_initialized});if(virtual_)return virtual_->buttons(out);
#if defined(__linux__) && !defined(__ANDROID__)
    auto fd=static_cast<int>(native_);KeyBits caps{},state{};if(ioctl(fd,EVIOCGBIT(EV_KEY,sizeof(caps)),caps.data())<0)return std::unexpected(last());std::size_t n=0;for(unsigned k=BTN_MISC;k<=KEY_MAX;++k)n+=bit(caps,k);if(out.empty())return n;if(out.size()<n)return std::unexpected(Status{Error::buffer_too_small,static_cast<std::int64_t>(n)});if(ioctl(fd,EVIOCGKEY(sizeof(state)),state.data())<0)return std::unexpected(last());n=0;for(unsigned k=BTN_MISC;k<=KEY_MAX;++k)if(bit(caps,k))out[n++]={k,bit(state,k)};return n;
#else
    (void)out;return std::unexpected(Status{Error::unsupported});
#endif
}
Result<std::size_t> Joystick::read(std::span<Sample> out) noexcept {if(!is_open())return std::unexpected(Status{Error::not_initialized});if(out.empty())return std::size_t{};if(virtual_)return virtual_->read(out);
#if defined(__linux__) && !defined(__ANDROID__)
    input_event events[64];auto n=std::min(out.size(),std::size(events));ssize_t bytes;do{bytes=::read(static_cast<int>(native_),events,n*sizeof(input_event));}while(bytes<0&&errno==EINTR);if(bytes<0){if(errno==EAGAIN||errno==EWOULDBLOCK)return std::size_t{};return std::unexpected(last());}if(bytes%sizeof(input_event))return std::unexpected(Status{Error::native_failure});n=static_cast<std::size_t>(bytes)/sizeof(input_event);for(std::size_t k=0;k<n;++k)out[k]={events[k].type,events[k].code,events[k].value};return n;
#else
    return std::unexpected(Status{Error::unsupported});
#endif
}
}
