#include <uwf/hid_report.hpp>
#include <bit>
#include <cstring>
namespace uwf {
Status parse_hid_report(std::span<const std::byte> bytes,HidFieldVisitor visitor,void* ctx) noexcept {
    if(!visitor||bytes.empty())return {Error::invalid_argument};
    struct Global {std::uint32_t page{},size{},count{};std::int64_t min{},max{};std::uint8_t id{};};
    Global g{};detail::Buffer<Global,4> stack;detail::Buffer<HidUsageRange,8> usage;
    // HID report IDs are one byte by specification. Separate offsets for each kind.
    std::array<std::array<std::uint32_t,256>,3> offsets{};
    std::optional<std::uint32_t> range;std::size_t depth=0;bool ids=false,unnumbered=false;
    for(std::size_t pos=0;pos<bytes.size();){
        auto prefix=std::to_integer<unsigned>(bytes[pos++]);if(prefix==0xfe)return {Error::unsupported};
        unsigned n=prefix&3;if(n==3)n=4;if(n>bytes.size()-pos)return {Error::invalid_argument};
        std::uint32_t value=0;for(unsigned i=0;i<n;++i)value|=std::uint32_t(std::to_integer<unsigned>(bytes[pos++]))<<(8*i);
        auto signed_value=static_cast<std::int64_t>(value);if(n&&(value&(std::uint32_t(1)<<(n*8-1))))signed_value-=std::int64_t(1)<<(n*8);
        const auto tag=prefix>>4,type=(prefix>>2)&3;
        if(type==1){switch(tag){
        case 0:if(value>0xffff)return {Error::invalid_argument};g.page=value;break;
        case 1:g.min=signed_value;break;case 2:g.max=g.min<0?signed_value:value;break;
        case 7:g.size=value;break;case 8:if(!value||value>255||unnumbered)return {Error::invalid_argument};g.id=static_cast<std::uint8_t>(value);ids=true;break;
        case 9:g.count=value;break;case 10:if(!stack.push(g))return {Error::out_of_memory};break;
        case 11:if(!stack.size())return {Error::invalid_argument};g=stack[stack.size()-1];stack.erase(stack.size()-1);break;
        default:break;}continue;}
        if(type==2){auto u=n==4?value:(g.page<<16)|(value&0xffff);switch(tag){
        case 0:if(range)return {Error::invalid_argument};if(!usage.push({u,u}))return {Error::out_of_memory};break;
        case 1:if(range)return {Error::invalid_argument};range=u;break;
        case 2:if(!range||u<*range||((u^*range)>>16))return {Error::invalid_argument};if(!usage.push({*range,u}))return {Error::out_of_memory};range.reset();break;
        case 10:return {Error::unsupported}; // alternate usage sets require explicit selection
        default:break;}continue;}
        if(type!=0)continue;if(range)return {Error::invalid_argument};
        if(tag==10)++depth;else if(tag==12){if(!depth)return {Error::invalid_argument};--depth;}
        else if(tag==8||tag==9||tag==11){
            if(!g.size||!g.count||g.max<g.min||(!g.id&&ids))return {Error::invalid_argument};if(!g.id)unnumbered=true;
            const unsigned kind=tag==8?0:tag==9?1:2;auto& offset=offsets[kind][g.id];auto length=std::uint64_t(g.size)*g.count;
            if(length>UINT32_MAX-offset)return {Error::invalid_argument};
            HidField field{static_cast<HidReportKind>(kind),g.id,offset,g.size,g.count,value,g.min,g.max};offset+=static_cast<std::uint32_t>(length);
            if(!visitor(ctx,field,usage.view()))return {};
        }else return {Error::unsupported};
        usage.clear();range.reset();
    }
    if(depth||stack.size()||range)return {Error::invalid_argument};return {};
}
}

namespace uwf {
namespace {
template<unsigned Bytes,bool Signed>
void decode_aligned(const std::byte* __restrict src,std::int64_t* __restrict dst,std::size_t n) noexcept {
    for(std::size_t i=0;i<n;++i){
        using Word=std::conditional_t<Bytes==1,std::uint8_t,std::conditional_t<Bytes==2,std::uint16_t,std::uint32_t>>;
        Word v{};
        if constexpr(std::endian::native==std::endian::little) {
            std::memcpy(&v,src+i*Bytes,Bytes);
        } else {
            for(unsigned k=0;k<Bytes;++k)v|=static_cast<Word>(std::to_integer<std::uint32_t>(src[i*Bytes+k])<<(8*k));
        }
        if constexpr(Signed){
            if constexpr(Bytes==1)dst[i]=static_cast<std::int8_t>(v);
            if constexpr(Bytes==2)dst[i]=static_cast<std::int16_t>(v);
            if constexpr(Bytes==4)dst[i]=static_cast<std::int32_t>(v);
        }else dst[i]=v;
    }
}
}
Result<std::size_t> hid_read_values(std::span<const std::byte> report,const HidField& f,std::span<std::int64_t> output) noexcept {
    if(!f.bit_size||f.bit_size>32)return std::unexpected(Status{Error::invalid_argument});
    if(f.report_id){if(report.empty()||std::to_integer<unsigned>(report.front())!=f.report_id)return std::unexpected(Status{Error::invalid_argument});report=report.subspan(1);}
    const auto end=std::uint64_t(f.bit_offset)+std::uint64_t(f.count)*f.bit_size;
    if((end+7)/8>report.size())return std::unexpected(Status{Error::buffer_too_small});
    if(output.size()<f.count)return std::unexpected(Status{Error::buffer_too_small,f.count});
    if(!f.count)return std::size_t{};
    // Reject overlapping input/output before restrict-based loops.
    const auto a=reinterpret_cast<std::uintptr_t>(report.data()),b=reinterpret_cast<std::uintptr_t>(output.data());
    if(a<=b?b-a<report.size():a-b<std::uint64_t(f.count)*sizeof(std::int64_t))return std::unexpected(Status{Error::invalid_argument});
    if(!(f.bit_offset%8)&&(f.bit_size==8||f.bit_size==16||f.bit_size==32)){
        const auto* src=report.data()+f.bit_offset/8;auto* dst=output.data();const bool sign=f.logical_min<0;
        switch(f.bit_size){
        case 8:if(sign)decode_aligned<1,true>(src,dst,f.count);else decode_aligned<1,false>(src,dst,f.count);break;
        case 16:if(sign)decode_aligned<2,true>(src,dst,f.count);else decode_aligned<2,false>(src,dst,f.count);break;
        case 32:if(sign)decode_aligned<4,true>(src,dst,f.count);else decode_aligned<4,false>(src,dst,f.count);break;
        }
    }else{
        const auto mask=(std::uint64_t{1}<<f.bit_size)-1;const auto sign_mask=std::uint64_t{1}<<(f.bit_size-1);
        for(std::uint32_t i=0;i<f.count;++i){
            const auto offset=std::uint64_t(f.bit_offset)+std::uint64_t(i)*f.bit_size;
            const auto byte=static_cast<std::size_t>(offset/8);const auto shift=unsigned(offset%8);const auto n=(shift+f.bit_size+7)/8;
            std::uint64_t v=0;for(unsigned j=0;j<n;++j)v|=std::uint64_t(std::to_integer<unsigned>(report[byte+j]))<<(j*8);
            v=(v>>shift)&mask;output[i]=static_cast<std::int64_t>(v)-((f.logical_min<0&&(v&sign_mask))?std::int64_t{1}<<f.bit_size:0);
        }
    }
    return f.count;
}
}
