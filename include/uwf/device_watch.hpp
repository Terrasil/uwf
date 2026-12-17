#pragma once
#include <uwf/platform.hpp>
namespace uwf {
// Linux native input-device node change notifications (evdev, joystick, hidraw).
// No thread or periodic polling. A true result requests a fresh inventory;
// it is not a guarantee of a particular physical device or stable identity.
class DeviceWatch {
    int fd_=-1;
public:
    DeviceWatch()=default;DeviceWatch(const DeviceWatch&)=delete;DeviceWatch& operator=(const DeviceWatch&)=delete;
    [[nodiscard]] bool is_open()const noexcept{return fd_!=-1;}
    [[nodiscard]] Status open() noexcept;
    [[nodiscard]] Status close() noexcept;
    // Timeout 0: nonblocking; UINT32_MAX: indefinite. Other filesystem
    // notifications can wake early with false. Interrupted wait: not_ready.
    [[nodiscard]] Result<bool> wait(std::uint32_t timeout_ms=UINT32_MAX) noexcept;
    // Borrowed pollable descriptor, valid until close. Single-owner object.
    [[nodiscard]] int native_handle()const noexcept{return fd_;}
};
}
