#include <tpl/device_watch.hpp>
#if defined(__linux__) && !defined(__ANDROID__)
#include <sys/inotify.h>
#include <poll.h>
#include <unistd.h>
#include <cerrno>
#include <cstring>
namespace {
constexpr std::uint32_t mask=IN_CREATE|IN_DELETE|IN_MOVED_FROM|IN_MOVED_TO|IN_ATTRIB|IN_DELETE_SELF|IN_MOVE_SELF;
tpl::Status last() noexcept{return {tpl::Error::native_failure,errno};}
}
#endif
namespace tpl {
Status DeviceWatch::open() noexcept {if(is_open())return {Error::already_initialized};
#if defined(__linux__) && !defined(__ANDROID__)
    int fd=inotify_init1(IN_NONBLOCK|IN_CLOEXEC);if(fd<0)return last();
    if(inotify_add_watch(fd,"/dev",mask)<0){auto s=last();::close(fd);return s;}
    if(inotify_add_watch(fd,"/dev/input",mask)<0&&errno!=ENOENT){auto s=last();::close(fd);return s;}fd_=fd;return {};
#else
    return {Error::unsupported};
#endif
}
Status DeviceWatch::close() noexcept {if(!is_open())return {Error::not_initialized};
#if defined(__linux__) && !defined(__ANDROID__)
    auto fd=fd_;fd_=-1;return ::close(fd)==0?Status{}:last();
#else
    return {Error::unsupported};
#endif
}
Result<bool> DeviceWatch::wait(std::uint32_t ms) noexcept {if(!is_open())return std::unexpected(Status{Error::not_initialized});
#if defined(__linux__) && !defined(__ANDROID__)
    if(ms!=UINT32_MAX&&ms>INT32_MAX)return std::unexpected(Status{Error::invalid_argument});pollfd p{fd_,POLLIN,0};int n=::poll(&p,1,ms==UINT32_MAX?-1:static_cast<int>(ms));if(n==0)return false;if(n<0)return std::unexpected(errno==EINTR?Status{Error::not_ready,errno}:last());if(!(p.revents&POLLIN))return std::unexpected(Status{Error::native_failure});
    alignas(inotify_event) std::byte bytes[4096];ssize_t size=::read(fd_,bytes,sizeof(bytes));if(size<0){if(errno==EAGAIN)return false;return std::unexpected(last());}bool changed=false;
    for(std::size_t i=0;i<static_cast<std::size_t>(size);){inotify_event e{};if(static_cast<std::size_t>(size)-i<sizeof(e))return std::unexpected(Status{Error::native_failure});std::memcpy(&e,bytes+i,sizeof(e));i+=sizeof(e);if(e.len>static_cast<std::size_t>(size)-i)return std::unexpected(Status{Error::native_failure});std::string_view name;if(e.len){const char* s=reinterpret_cast<const char*>(bytes+i);auto* end=static_cast<const char*>(std::memchr(s,0,e.len));if(!end)return std::unexpected(Status{Error::native_failure});name={s,static_cast<std::size_t>(end-s)};}i+=e.len;
        if(e.mask&(IN_Q_OVERFLOW|IN_IGNORED|IN_DELETE_SELF|IN_MOVE_SELF))changed=true;
        if(name=="input"){changed=true;if(e.mask&(IN_CREATE|IN_MOVED_TO)){if(inotify_add_watch(fd_,"/dev/input",mask)<0&&errno!=ENOENT)return std::unexpected(last());}}
        if(name.starts_with("event")||name.starts_with("js")||name.starts_with("hidraw"))changed=true;
    }return changed;
#else
    (void)ms;return std::unexpected(Status{Error::unsupported});
#endif
}
}
