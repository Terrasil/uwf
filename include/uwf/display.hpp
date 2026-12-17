#pragma once
#include <cstdint>
#include <optional>
#include <span>
#include <array>
namespace uwf {
// Unknown is distinct from an explicitly reported absence. All values are snapshots.
enum class Support : std::uint8_t { unknown, no, yes };
enum class ColorSpace : std::uint8_t { unknown, srgb, linear_srgb, display_p3, rec2020_pq, rec2020_hlg };
enum class DisplayRotation : std::uint8_t { unknown, normal, rotate90, rotate180, rotate270 };
struct Chromaticity {float x{},y{};};
struct ColorPrimaries {Chromaticity red{},green{},blue{},white{};};
struct DisplayCapabilities {
    Support hdr_supported{}, hdr_active{}, wide_color_supported{}, vrr_supported{}, vrr_active{};
    Support hdr_pq{}, hdr_hlg{}, hdr_static_metadata{};
    ColorSpace active_color_space{};
    DisplayRotation rotation{};
    bool mirrored{}; // true only when the backend reports a reflected orientation
    std::optional<std::uint32_t> bits_per_component{}, physical_width_mm{}, physical_height_mm{};
    std::optional<float> min_luminance_nits{}, max_luminance_nits{}, max_full_frame_nits{}, sdr_white_nits{};
    std::optional<float> vrr_min_hz{}, vrr_max_hz{}, edr_current{}, edr_potential{};
    std::optional<ColorPrimaries> primaries{};
};
// EDID transport/validation is separate from the desktop state. A monitor's HDR
// capability is not proof that the OS is presenting HDR. No allocations.
// Invalid or truncated EDID returns nullopt; unsupported data remains unknown.
[[nodiscard]] std::optional<DisplayCapabilities> parse_edid(std::span<const std::uint8_t>) noexcept;
}
