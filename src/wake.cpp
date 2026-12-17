#include "native.hpp"
#include <cerrno>
#include <climits>
#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include <unistd.h>
#include <fcntl.h>
#include <poll.h>
#endif
namespace uwf::detail {
Status NativeOps::wake_init(Platform& p) noexcept {
#if defined(_WIN32)
    auto h=CreateEventW(nullptr,TRUE,FALSE,nullptr);
    if(!h)return {Error::native_failure,GetLastError()};
    p.wake_read_=reinterpret_cast<std::intptr_t>(h);
#else
    int fd[2];if(pipe(fd)<0)return {Error::native_failure,errno};
    for(auto f:fd)if(fcntl(f,F_SETFL,O_NONBLOCK)<0||fcntl(f,F_SETFD,FD_CLOEXEC)<0){auto err=errno;close(fd[0]);close(fd[1]);return {Error::native_failure,err};}
    p.wake_read_=fd[0];p.wake_write_=fd[1];
#endif
    return {};
}
void NativeOps::wake_shutdown(Platform& p) noexcept {
#if defined(_WIN32)
    if(p.wake_read_!=-1)CloseHandle(reinterpret_cast<HANDLE>(p.wake_read_));
#else
    if(p.wake_read_!=-1)close(static_cast<int>(p.wake_read_));if(p.wake_write_!=-1)close(static_cast<int>(p.wake_write_));
#endif
    p.wake_read_=p.wake_write_=-1;
}
Status NativeOps::wake_signal(Platform& p) noexcept {
#if defined(_WIN32)
    return SetEvent(reinterpret_cast<HANDLE>(p.wake_read_))?Status{}:Status{Error::native_failure,GetLastError()};
#else
    char c=1;ssize_t n;do{n=write(static_cast<int>(p.wake_write_),&c,1);}while(n<0&&errno==EINTR);
    if(n<0&&errno!=EAGAIN&&errno!=EWOULDBLOCK)return {Error::native_failure,errno};
#if defined(UWF_NATIVE_COCOA)
    if(p.backend_==Backend::cocoa)wake_cocoa();
#endif
    return {};
#endif
}
void NativeOps::wake_reset(Platform& p) noexcept {
#if defined(_WIN32)
    ResetEvent(reinterpret_cast<HANDLE>(p.wake_read_));
#else
    char bytes[64];ssize_t n;do{n=read(static_cast<int>(p.wake_read_),bytes,sizeof bytes);}while(n>0||(n<0&&errno==EINTR));
#endif
}
Status NativeOps::wait_fd(Platform& p,int fd,short events,std::uint32_t ms) noexcept {
#if defined(_WIN32)
    (void)p;(void)fd;(void)events;(void)ms;return {Error::unsupported};
#else
    pollfd fds[2]{{fd,events,0},{static_cast<int>(p.wake_read_),POLLIN,0}};
    // -1 is the only infinite timeout. Negative fd entries are ignored by poll.
    const auto n=::poll(fds,threading_enabled?2:1,ms==UINT32_MAX?-1:static_cast<int>(std::min(ms,static_cast<std::uint32_t>(INT_MAX))));
    if(n<0&&errno!=EINTR)return {Error::native_failure,errno};
    for(const auto& f:fds)if(f.revents&(POLLERR|POLLHUP|POLLNVAL))return {Error::native_failure};
    return {};
#endif
}
Status NativeOps::wait_headless(Platform& p,std::uint32_t ms) noexcept {
    if constexpr(!threading_enabled)if(ms==UINT32_MAX)return {Error::unsupported};
#if defined(_WIN32)
    if constexpr(threading_enabled)return WaitForSingleObject(reinterpret_cast<HANDLE>(p.wake_read_),ms)==WAIT_FAILED?Status{Error::native_failure,GetLastError()}:Status{};
    Sleep(ms);return {};
#else
    return wait_fd(p,-1,0,ms);
#endif
}
}
