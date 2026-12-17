#pragma once
#include <uwf/platform.hpp>
#include <uwf/hid_report.hpp>
namespace uwf {
// The visitor sees a borrowed UTF-8 path valid for the duration of the call.
using HidVisitor=bool (*)(void*,std::string_view) noexcept;
[[nodiscard]] Status enumerate_hid(HidVisitor visitor,void* context=nullptr) noexcept;
// Explicit lifetime; open an OS HID interface path (Linux hidraw, Windows device interface, or macOS IOService path).
// Reads are nonblocking on Linux; Windows uses overlapped I/O; macOS uses synchronous reports.
struct HidInfo {std::uint16_t vendor_id{},product_id{},version{};std::uint16_t usage_page{},usage{};std::uint32_t bus{},input_report_bytes{},output_report_bytes{},feature_report_bytes{},descriptor_bytes{};};
class HidDevice {
    friend class HidDecoder;
    std::intptr_t handle_=-1;
public:
    HidDevice()=default;HidDevice(const HidDevice&)=delete;HidDevice& operator=(const HidDevice&)=delete;
    [[nodiscard]] bool is_open() const noexcept{return handle_!=-1;}
    [[nodiscard]] Status open(std::string_view path) noexcept;
    [[nodiscard]] Status close() noexcept;
    [[nodiscard]] Result<HidInfo> info() const noexcept;
    // Raw descriptor where supported. Empty buffer queries required size.
    [[nodiscard]] Result<std::size_t> report_descriptor(std::span<std::byte> destination={}) const noexcept;
    [[nodiscard]] Result<std::size_t> read(std::span<std::byte>,std::uint32_t timeout_ms=0) noexcept;
    [[nodiscard]] Result<std::size_t> write(std::span<const std::byte>,std::uint32_t timeout_ms=0) noexcept;
    [[nodiscard]] Result<std::size_t> get_feature(std::span<std::byte>) noexcept;
    [[nodiscard]] Status set_feature(std::span<const std::byte>) noexcept;
};
// Windows native preparsed-data decoder. Input report layout is supplied by the
// OS rather than model tables. Native data indices are scoped to this collection.
struct HidControlRange {std::uint16_t usage_page{},usage_first{},usage_last{},index_first{},index_last{},link_collection{};std::uint8_t report_id{};bool button{};std::uint16_t bit_size{},report_count{};std::int32_t logical_min{},logical_max{};};
struct HidDataValue {std::uint32_t index{},raw_value{};};
using HidControlVisitor=bool(*)(void*,const HidControlRange&) noexcept;
class HidDecoder {
    void* native_{};
public:
    HidDecoder()=default;HidDecoder(const HidDecoder&)=delete;HidDecoder& operator=(const HidDecoder&)=delete;
    [[nodiscard]] bool initialized()const noexcept{return native_!=nullptr;}
    [[nodiscard]] Status init(const HidDevice&,HidReportKind kind=HidReportKind::input) noexcept;
    [[nodiscard]] Status shutdown() noexcept;
    [[nodiscard]] Status controls(HidControlVisitor,void* context=nullptr)const noexcept;
    [[nodiscard]] std::size_t capacity()const noexcept;
    [[nodiscard]] std::size_t report_bytes()const noexcept;
    // Caller owns output; allocate capacity() once. A missing button is OFF for
    // the report's ID; other report IDs are unchanged. Values are raw unsigned bits.
    // Repeated value arrays require native array decoding and are not returned.
    [[nodiscard]] Result<std::size_t> decode(std::span<const std::byte>,std::span<HidDataValue>) noexcept;
};

}
