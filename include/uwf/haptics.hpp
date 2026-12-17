#pragma once
#include <uwf/input_types.hpp>
namespace uwf {
enum class HapticWave : std::uint8_t { sine, square, triangle, saw_up, saw_down };
struct HapticEnvelope {std::uint16_t attack_ms{},attack_level{},fade_ms{},fade_level{};};
struct HapticCondition {std::uint16_t right_saturation{},left_saturation{};std::int16_t right_coefficient{},left_coefficient{};std::uint16_t deadband{};std::int16_t center{};};
struct HapticDesc {
    HapticEffect type=HapticEffect::rumble;
    HapticWave wave=HapticWave::sine;
    std::uint16_t duration_ms=1000,delay_ms{},direction{},strong{},weak{},period_ms=100,phase{};
    std::int16_t magnitude{},offset{},start_level{},end_level{};
    HapticEnvelope envelope{};std::array<HapticCondition,2> condition{};
};
struct HapticCapabilities {std::uint32_t effects{},waves{},slots{};bool gain{},autocenter{};
    [[nodiscard]] constexpr bool supports(HapticEffect e)const noexcept {auto i=unsigned(e);return i<32&&(effects&(1u<<i));}
    [[nodiscard]] constexpr bool supports(HapticWave e)const noexcept {auto i=unsigned(e);return i<32&&(waves&(1u<<i));}
};
// Explicit, optional native haptics. Linux evdev, other targets return unsupported.
// IDs and duration limits are those of the native driver, not a library-imposed table.
class Haptics {
    std::intptr_t native_=-1;
public:
    Haptics()=default;Haptics(const Haptics&)=delete;Haptics& operator=(const Haptics&)=delete;
    [[nodiscard]] bool is_open()const noexcept{return native_!=-1;}
    [[nodiscard]] Status open(std::string_view path) noexcept;
    [[nodiscard]] Status close() noexcept;
    [[nodiscard]] Result<HapticCapabilities> capabilities() const noexcept;
    [[nodiscard]] Result<std::int32_t> upload(const HapticDesc&,std::int32_t replace=-1) noexcept;
    [[nodiscard]] Status play(std::int32_t effect,std::int32_t repetitions=1) noexcept;
    [[nodiscard]] Status stop(std::int32_t effect) noexcept{return play(effect,0);}
    [[nodiscard]] Status erase(std::int32_t effect) noexcept;
    [[nodiscard]] Status gain(std::uint16_t value) noexcept;
    [[nodiscard]] Status autocenter(std::uint16_t value) noexcept;
};
}
