#pragma once
#include <uwf/platform.hpp>
namespace uwf {
// Physical controls (DDC/CI), not rendering exposure. Slow native calls, on demand only.
enum class MonitorControl : std::uint8_t { brightness, contrast };
struct MonitorControlRange {std::uint32_t minimum{},current{},maximum{};};
[[nodiscard]] Result<std::uint32_t> physical_monitor_count(std::uintptr_t display) noexcept;
[[nodiscard]] Result<MonitorControlRange> monitor_control(std::uintptr_t display,std::uint32_t index,MonitorControl) noexcept;
[[nodiscard]] Status set_monitor_control(std::uintptr_t display,std::uint32_t index,MonitorControl,std::uint32_t value) noexcept;
}
