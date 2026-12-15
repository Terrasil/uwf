#pragma once
#include <tpl/platform.hpp>
namespace tpl {
// The visitor sees a borrowed UTF-8 path valid for the duration of the call.
using HidVisitor=bool (*)(void*,std::string_view) noexcept;
[[nodiscard]] Status enumerate_hid(HidVisitor visitor,void* context=nullptr) noexcept;
// Explicit lifetime; open an OS HID interface path (Linux hidraw, Windows device interface, or macOS IOService path).
// Reads are nonblocking on Linux; Windows uses overlapped I/O; macOS uses synchronous reports.
class HidDevice {
    std::intptr_t handle_=-1;
public:
    HidDevice()=default;HidDevice(const HidDevice&)=delete;HidDevice& operator=(const HidDevice&)=delete;
    [[nodiscard]] bool is_open() const noexcept{return handle_!=-1;}
    [[nodiscard]] Status open(std::string_view path) noexcept;
    [[nodiscard]] Status close() noexcept;
    [[nodiscard]] Result<std::size_t> read(std::span<std::byte>,std::uint32_t timeout_ms=0) noexcept;
    [[nodiscard]] Result<std::size_t> write(std::span<const std::byte>,std::uint32_t timeout_ms=0) noexcept;
    [[nodiscard]] Result<std::size_t> get_feature(std::span<std::byte>) noexcept;
    [[nodiscard]] Status set_feature(std::span<const std::byte>) noexcept;
};
}
