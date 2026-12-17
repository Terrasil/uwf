#pragma once
#include <uwf/platform.hpp>
namespace uwf {
// Model-independent HID report layout. Bit offsets exclude the report-ID byte.
enum class HidReportKind : std::uint8_t { input, output, feature };
struct HidUsageRange {std::uint32_t first{},last{};}; // page in upper 16 bits
struct HidField {
    HidReportKind kind{};
    std::uint8_t report_id{};
    std::uint32_t bit_offset{},bit_size{},count{},flags{};
    std::int64_t logical_min{},logical_max{};
    [[nodiscard]] constexpr bool constant() const noexcept {return flags&1;}
    [[nodiscard]] constexpr bool variable() const noexcept {return flags&2;}
    [[nodiscard]] constexpr bool relative() const noexcept {return flags&4;}
};
// Borrowed usage ranges valid only during the callback, in descriptor order.
using HidFieldVisitor=bool(*)(void*,const HidField&,std::span<const HidUsageRange>) noexcept;
[[nodiscard]] Status parse_hid_report(std::span<const std::byte>,HidFieldVisitor,void* context=nullptr) noexcept;
// Variable controls repeat the final usage if there are fewer usages than fields.
// Arrays return the usage associated with an index (caller resolves logical value).
[[nodiscard]] constexpr std::optional<std::uint32_t> hid_usage_at(std::span<const HidUsageRange> usages,std::uint32_t index,bool repeat_last=false) noexcept {
    for(auto r:usages){if(r.last<r.first)return {};auto n=std::uint64_t(r.last)-r.first+1;if(index<n)return r.first+index;index-=static_cast<std::uint32_t>(n);}
    if(repeat_last&&!usages.empty())return usages.back().last;return {};
}
// Wire-format reports, including the ID prefix when report_id != 0. No heap/locks.
// For descriptors without IDs, omit any transport-specific artificial leading zero.
[[nodiscard]] inline Result<std::int64_t> hid_read_value(std::span<const std::byte> report,const HidField& f,std::uint32_t index) noexcept {
    if(index>=f.count||!f.bit_size||f.bit_size>32)return std::unexpected(Status{Error::invalid_argument});
    if(f.report_id){if(report.empty()||std::to_integer<unsigned>(report.front())!=f.report_id)return std::unexpected(Status{Error::invalid_argument});report=report.subspan(1);}
    const auto offset=std::uint64_t(f.bit_offset)+std::uint64_t(index)*f.bit_size;
    const auto end=offset+f.bit_size;if((end+7)/8>report.size())return std::unexpected(Status{Error::buffer_too_small});
    auto byte=static_cast<std::size_t>(offset/8);unsigned shift=offset%8;unsigned n=(shift+f.bit_size+7)/8;std::uint64_t v=0;
    for(unsigned i=0;i<n;++i)v|=std::uint64_t(std::to_integer<unsigned>(report[byte+i]))<<(i*8);
    v=(v>>shift)&((std::uint64_t(1)<<f.bit_size)-1);
    if(f.logical_min<0&&(v&(std::uint64_t(1)<<(f.bit_size-1))))return static_cast<std::int64_t>(v)-(std::int64_t(1)<<f.bit_size);
    return static_cast<std::int64_t>(v);
}
// Bulk decode of an entire scalar field. The report ID and bounds are validated once.
// 8/16/32-bit byte-aligned fields use independent contiguous loads, suitable for
// compiler autovectorization. Output must not overlap the report. No allocation.
[[nodiscard]] Result<std::size_t> hid_read_values(std::span<const std::byte> report,const HidField&,
                                                  std::span<std::int64_t> output) noexcept;
[[nodiscard]] inline Status hid_write_value(std::span<std::byte> report,const HidField& f,std::uint32_t index,std::int64_t value) noexcept {
    if(index>=f.count||!f.bit_size||f.bit_size>32||f.constant())return {Error::invalid_argument};
    const auto min=f.logical_min<0?-(std::int64_t(1)<<(f.bit_size-1)):0;
    const auto max=f.logical_min<0?(std::int64_t(1)<<(f.bit_size-1))-1:(std::int64_t(1)<<f.bit_size)-1;
    if(value<min||value>max||value<f.logical_min||value>f.logical_max)return {Error::invalid_argument};
    if(f.report_id){if(report.empty()||std::to_integer<unsigned>(report.front())!=f.report_id)return {Error::invalid_argument};report=report.subspan(1);}
    const auto offset=std::uint64_t(f.bit_offset)+std::uint64_t(index)*f.bit_size;
    if((offset+f.bit_size+7)/8>report.size())return {Error::buffer_too_small};
    auto byte=static_cast<std::size_t>(offset/8);unsigned shift=offset%8;unsigned n=(shift+f.bit_size+7)/8;std::uint64_t v=0;
    for(unsigned i=0;i<n;++i)v|=std::uint64_t(std::to_integer<unsigned>(report[byte+i]))<<(i*8);
    const auto mask=(std::uint64_t(1)<<f.bit_size)-1;v=(v&~(mask<<shift))|((static_cast<std::uint64_t>(value)&mask)<<shift);
    for(unsigned i=0;i<n;++i)report[byte+i]=std::byte((v>>(i*8))&255);return {};
}
}
