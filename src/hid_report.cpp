#include <tpl/hid_report.hpp>
namespace tpl {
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
