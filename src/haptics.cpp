#include <tpl/haptics.hpp>
#if defined(__linux__) && !defined(__ANDROID__)
#include <linux/input.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <cerrno>
#include <cstring>
namespace {
using namespace tpl;
Status last() noexcept{return {Error::native_failure,errno};}
constexpr std::array<unsigned,8> types{FF_RUMBLE,FF_CONSTANT,FF_PERIODIC,FF_RAMP,FF_SPRING,FF_DAMPER,FF_FRICTION,FF_INERTIA};
constexpr std::array<unsigned,5> waves{FF_SINE,FF_SQUARE,FF_TRIANGLE,FF_SAW_UP,FF_SAW_DOWN};
Status send(int fd,unsigned code,int value) noexcept {input_event e{};e.type=EV_FF;e.code=static_cast<__u16>(code);e.value=value;ssize_t n;do{n=::write(fd,&e,sizeof(e));}while(n<0&&errno==EINTR);return n==sizeof(e)?Status{}:n<0?last():Status{Error::native_failure};}
ff_envelope envelope(HapticEnvelope e) noexcept{return {e.attack_ms,e.attack_level,e.fade_ms,e.fade_level};}
}
#endif
namespace tpl {
Status Haptics::open(std::string_view path) noexcept {
    if(is_open())return {Error::already_initialized};if(path.empty()||path.find('\0')!=std::string_view::npos)return {Error::invalid_argument};
#if defined(__linux__) && !defined(__ANDROID__)
    char local[512];auto* p=path.size()<sizeof(local)?local:new(std::nothrow) char[path.size()+1];if(!p)return {Error::out_of_memory};std::memcpy(p,path.data(),path.size());p[path.size()]=0;int fd=::open(p,O_RDWR|O_NONBLOCK|O_CLOEXEC);if(p!=local)delete[] p;if(fd<0)return last();int count=0;if(ioctl(fd,EVIOCGEFFECTS,&count)<0){auto s=last();::close(fd);return s;}if(count<=0){::close(fd);return {Error::unsupported};}native_=fd;return {};
#else
    return {Error::unsupported};
#endif
}
Status Haptics::close() noexcept {if(!is_open())return {Error::not_initialized};
#if defined(__linux__) && !defined(__ANDROID__)
    int fd=static_cast<int>(native_);native_=-1;return ::close(fd)==0?Status{}:last();
#else
    return {Error::unsupported};
#endif
}
Result<HapticCapabilities> Haptics::capabilities()const noexcept {if(!is_open())return std::unexpected(Status{Error::not_initialized});
#if defined(__linux__) && !defined(__ANDROID__)
    std::array<unsigned char,(FF_MAX+8)/8> bits{};int slots=0;int fd=static_cast<int>(native_);if(ioctl(fd,EVIOCGBIT(EV_FF,bits.size()),bits.data())<0||ioctl(fd,EVIOCGEFFECTS,&slots)<0)return std::unexpected(last());auto bit=[&](unsigned k){return (bits[k/8]&(1u<<(k%8)))!=0;};HapticCapabilities c{};c.slots=static_cast<unsigned>(std::max(0,slots));for(unsigned i=0;i<types.size();++i)if(bit(types[i]))c.effects|=1u<<i;for(unsigned i=0;i<waves.size();++i)if(bit(waves[i]))c.waves|=1u<<i;c.gain=bit(FF_GAIN);c.autocenter=bit(FF_AUTOCENTER);return c;
#else
    return std::unexpected(Status{Error::unsupported});
#endif
}
Result<std::int32_t> Haptics::upload(const HapticDesc& d,std::int32_t replace) noexcept {if(!is_open())return std::unexpected(Status{Error::not_initialized});
#if defined(__linux__) && !defined(__ANDROID__)
    auto type=unsigned(d.type),wave=unsigned(d.wave);if(type>=types.size()||wave>=waves.size()||replace< -1||replace>INT16_MAX||!d.duration_ms||(d.type==HapticEffect::periodic&&!d.period_ms))return std::unexpected(Status{Error::invalid_argument});
    ff_effect f{};f.type=types[type];f.id=static_cast<__s16>(replace);f.direction=d.direction;f.replay={d.duration_ms,d.delay_ms};
    switch(d.type){case HapticEffect::rumble:f.u.rumble={d.strong,d.weak};break;case HapticEffect::constant:f.u.constant={d.magnitude,envelope(d.envelope)};break;case HapticEffect::ramp:f.u.ramp={d.start_level,d.end_level,envelope(d.envelope)};break;
    case HapticEffect::periodic:f.u.periodic.waveform=waves[wave];f.u.periodic.period=d.period_ms;f.u.periodic.magnitude=d.magnitude;f.u.periodic.offset=d.offset;f.u.periodic.phase=d.phase;f.u.periodic.envelope=envelope(d.envelope);break;
    default:for(unsigned i=0;i<2;++i){auto c=d.condition[i];f.u.condition[i]={c.right_saturation,c.left_saturation,c.right_coefficient,c.left_coefficient,c.deadband,c.center};}break;}
    if(ioctl(static_cast<int>(native_),EVIOCSFF,&f)<0)return std::unexpected(last());return f.id;
#else
    (void)d;(void)replace;return std::unexpected(Status{Error::unsupported});
#endif
}
Status Haptics::play(std::int32_t id,std::int32_t repetitions) noexcept {if(!is_open())return {Error::not_initialized};if(id<0||id>INT16_MAX||repetitions<0)return {Error::invalid_argument};
#if defined(__linux__) && !defined(__ANDROID__)
    if(id>=FF_GAIN)return {Error::invalid_argument};return send(static_cast<int>(native_),id,repetitions);
#else
    return {Error::unsupported};
#endif
}
Status Haptics::erase(std::int32_t id) noexcept {if(!is_open())return {Error::not_initialized};if(id<0||id>INT16_MAX)return {Error::invalid_argument};
#if defined(__linux__) && !defined(__ANDROID__)
    return ioctl(static_cast<int>(native_),EVIOCRMFF,id)==0?Status{}:last();
#else
    return {Error::unsupported};
#endif
}
Status Haptics::gain(std::uint16_t value) noexcept {if(!is_open())return {Error::not_initialized};
#if defined(__linux__) && !defined(__ANDROID__)
    return send(static_cast<int>(native_),FF_GAIN,value);
#else
    (void)value;return {Error::unsupported};
#endif
}
Status Haptics::autocenter(std::uint16_t value) noexcept {if(!is_open())return {Error::not_initialized};
#if defined(__linux__) && !defined(__ANDROID__)
    return send(static_cast<int>(native_),FF_AUTOCENTER,value);
#else
    (void)value;return {Error::unsupported};
#endif
}
}
