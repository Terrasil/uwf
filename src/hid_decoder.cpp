#include <tpl/hid.hpp>
#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <hidsdi.h>
#include <hidpi.h>
#include <memory>
namespace {
using namespace tpl;
struct Decoder {
    PHIDP_PREPARSED_DATA pp{};HIDP_REPORT_TYPE type{};HIDP_CAPS caps{};ULONG max{};std::size_t bytes{};
    std::unique_ptr<HIDP_DATA[]> scratch;std::unique_ptr<std::uint8_t[]> button_indices;std::size_t indices{};detail::Buffer<HidControlRange,16> fields;
    ~Decoder(){if(pp)HidD_FreePreparsedData(pp);}
};
Status hid_status(NTSTATUS n) noexcept{return n==HIDP_STATUS_SUCCESS?Status{}:Status{Error::native_failure,n};}
template<class Cap> HidControlRange field(const Cap& c,bool button) noexcept {
    HidControlRange r{};r.usage_page=c.UsagePage;r.report_id=c.ReportID;r.link_collection=c.LinkCollection;r.button=button;
    if(c.IsRange){r.usage_first=c.Range.UsageMin;r.usage_last=c.Range.UsageMax;r.index_first=c.Range.DataIndexMin;r.index_last=c.Range.DataIndexMax;}
    else{r.usage_first=r.usage_last=c.NotRange.Usage;r.index_first=r.index_last=c.NotRange.DataIndex;}
    if constexpr(std::is_same_v<Cap,HIDP_VALUE_CAPS>){r.bit_size=c.BitSize;r.report_count=c.ReportCount;r.logical_min=c.LogicalMin;r.logical_max=c.LogicalMax;}else{r.bit_size=1;r.report_count=1;r.logical_max=1;}
    return r;
}
}
#endif
namespace tpl {
Status HidDecoder::init(const HidDevice& dev,HidReportKind kind) noexcept {
    if(initialized())return {Error::already_initialized};if(!dev.is_open())return {Error::not_initialized};if(kind>HidReportKind::feature)return {Error::invalid_argument};
#if defined(_WIN32)
    auto d=std::unique_ptr<Decoder>(new(std::nothrow) Decoder);if(!d)return {Error::out_of_memory};
    if(!HidD_GetPreparsedData(reinterpret_cast<HANDLE>(dev.handle_),&d->pp))return {Error::native_failure,GetLastError()};
    if(auto s=hid_status(HidP_GetCaps(d->pp,&d->caps));!s)return s;
    USHORT nb{},nv{};switch(kind){case HidReportKind::input:d->type=HidP_Input;nb=d->caps.NumberInputButtonCaps;nv=d->caps.NumberInputValueCaps;d->bytes=d->caps.InputReportByteLength;break;case HidReportKind::output:d->type=HidP_Output;nb=d->caps.NumberOutputButtonCaps;nv=d->caps.NumberOutputValueCaps;d->bytes=d->caps.OutputReportByteLength;break;case HidReportKind::feature:d->type=HidP_Feature;nb=d->caps.NumberFeatureButtonCaps;nv=d->caps.NumberFeatureValueCaps;d->bytes=d->caps.FeatureReportByteLength;break;}
    if(!d->bytes)return {Error::unsupported};d->max=HidP_MaxDataListLength(d->type,d->pp);if(d->max){d->scratch.reset(new(std::nothrow) HIDP_DATA[d->max]);if(!d->scratch)return {Error::out_of_memory};}
    d->indices=kind==HidReportKind::input?d->caps.NumberInputDataIndices:kind==HidReportKind::output?d->caps.NumberOutputDataIndices:d->caps.NumberFeatureDataIndices;
    if(d->indices){d->button_indices.reset(new(std::nothrow) std::uint8_t[d->indices]{});if(!d->button_indices)return {Error::out_of_memory};}
    if(!d->fields.reserve(std::size_t(nb)+nv))return {Error::out_of_memory};
    if(nb){auto caps=std::unique_ptr<HIDP_BUTTON_CAPS[]>(new(std::nothrow) HIDP_BUTTON_CAPS[nb]);if(!caps)return {Error::out_of_memory};if(auto s=hid_status(HidP_GetButtonCaps(d->type,caps.get(),&nb,d->pp));!s)return s;for(unsigned i=0;i<nb;++i)if(!d->fields.push(field(caps[i],true)))return {Error::out_of_memory};}
    if(nv){auto caps=std::unique_ptr<HIDP_VALUE_CAPS[]>(new(std::nothrow) HIDP_VALUE_CAPS[nv]);if(!caps)return {Error::out_of_memory};if(auto s=hid_status(HidP_GetValueCaps(d->type,caps.get(),&nv,d->pp));!s)return s;for(unsigned i=0;i<nv;++i)if(!d->fields.push(field(caps[i],false)))return {Error::out_of_memory};}
    for(const auto& f:d->fields.view())if(f.button)for(std::size_t i=f.index_first;i<=f.index_last&&i<d->indices;++i)d->button_indices[i]=1;
    native_=d.release();return {};
#else
    return {Error::unsupported};
#endif
}
Status HidDecoder::shutdown() noexcept {if(!initialized())return {Error::not_initialized};
#if defined(_WIN32)
    delete static_cast<Decoder*>(native_);native_=nullptr;return {};
#else
    return {Error::unsupported};
#endif
}
Status HidDecoder::controls(HidControlVisitor visitor,void* context)const noexcept {if(!visitor)return {Error::invalid_argument};if(!initialized())return {Error::not_initialized};
#if defined(_WIN32)
    for(auto& f:static_cast<const Decoder*>(native_)->fields.view())if(!visitor(context,f))break;return {};
#else
    (void)context;return {Error::unsupported};
#endif
}
std::size_t HidDecoder::capacity()const noexcept {
#if defined(_WIN32)
    if(initialized())return static_cast<const Decoder*>(native_)->max;
#endif
    return 0;
}
std::size_t HidDecoder::report_bytes()const noexcept {
#if defined(_WIN32)
    if(initialized())return static_cast<const Decoder*>(native_)->bytes;
#endif
    return 0;
}
Result<std::size_t> HidDecoder::decode(std::span<const std::byte> report,std::span<HidDataValue> out) noexcept {if(!initialized())return std::unexpected(Status{Error::not_initialized});
#if defined(_WIN32)
    auto& d=*static_cast<Decoder*>(native_);if(report.size()!=d.bytes)return std::unexpected(Status{Error::invalid_argument});if(out.size()<d.max)return std::unexpected(Status{Error::buffer_too_small,d.max});if(!d.max)return std::size_t{};ULONG n=d.max;
    auto s=hid_status(HidP_GetData(d.type,d.scratch.get(),&n,d.pp,reinterpret_cast<PCHAR>(const_cast<std::byte*>(report.data())),static_cast<ULONG>(report.size())));if(!s)return std::unexpected(s);
    for(ULONG i=0;i<n;++i){const auto& v=d.scratch[i];out[i]={v.DataIndex,v.DataIndex<d.indices&&d.button_indices[v.DataIndex]?std::uint32_t(v.On!=0):static_cast<std::uint32_t>(v.RawValue)};}return static_cast<std::size_t>(n);
#else
    (void)report;(void)out;return std::unexpected(Status{Error::unsupported});
#endif
}
}
