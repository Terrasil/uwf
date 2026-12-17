#include <uwf/uwf.hpp>
#include <cstdlib>
#include <cstdio>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);std::abort();}}while(false)
using namespace uwf;
int main(){
    // Numbered mouse report, 3 buttons + padding + two signed 12-bit axes.
    constexpr std::uint8_t raw[]={0x05,1,0x09,2,0xa1,1,0x85,7,0x05,9,0x19,1,0x29,3,0x15,0,0x25,1,0x75,1,0x95,3,0x81,2,0x75,5,0x95,1,0x81,3,0x05,1,0x09,0x30,0x09,0x31,0x16,0,0xf8,0x26,0xff,7,0x75,12,0x95,2,0x81,6,0xc0};
    struct Context {std::array<HidField,3> fields{};unsigned n{};};Context c;
    auto visit=[](void* ptr,const HidField& f,std::span<const HidUsageRange> usage)noexcept{auto& c=*static_cast<Context*>(ptr);CHECK(c.n<3);c.fields[c.n]=f;
        if(c.n==0){CHECK(f.bit_offset==0&&f.count==3&&f.bit_size==1);CHECK(hid_usage_at(usage,2)==0x90003);CHECK(!hid_usage_at(usage,3));CHECK(hid_usage_at(usage,99,true)==0x90003);}
        if(c.n==1)CHECK(f.constant()&&f.bit_offset==3);
        if(c.n==2){CHECK(f.bit_offset==8&&f.count==2&&f.bit_size==12&&f.relative());CHECK(f.logical_min==-2048&&f.logical_max==2047);CHECK(hid_usage_at(usage,0)==0x10030);CHECK(hid_usage_at(usage,1)==0x10031);}
        ++c.n;return true;};
    CHECK(parse_hid_report(std::as_bytes(std::span(raw)),visit,&c));CHECK(c.n==3);
    std::array<std::byte,5> report{std::byte{7},std::byte{0xf8}};
    CHECK(hid_write_value(report,c.fields[0],0,1));CHECK(hid_write_value(report,c.fields[0],2,1));CHECK(report[1]==std::byte{0xfd});
    CHECK(hid_write_value(report,c.fields[2],0,-2048));CHECK(hid_write_value(report,c.fields[2],1,2047));CHECK(hid_read_value(report,c.fields[2],0)==-2048);CHECK(hid_read_value(report,c.fields[2],1)==2047);
    CHECK(hid_read_value(report,c.fields[0],0)==1&&hid_read_value(report,c.fields[0],1)==0&&hid_read_value(report,c.fields[0],2)==1);
    CHECK(!hid_write_value(report,c.fields[2],0,2048));CHECK(!hid_write_value(report,c.fields[1],0,0));CHECK(!hid_read_value(report,c.fields[2],2));CHECK(!hid_read_value(std::span(report).first(3),c.fields[2],1));report[0]=std::byte{8};CHECK(!hid_read_value(report,c.fields[0],0));
    auto noop=[](void*,const HidField&,std::span<const HidUsageRange>)noexcept{return true;};
    CHECK(!parse_hid_report(std::as_bytes(std::span(raw).first(sizeof(raw)-1)),noop));
    constexpr std::uint8_t bad[]={0xb4};CHECK(!parse_hid_report(std::as_bytes(std::span(bad)),noop));
    constexpr std::uint8_t long_item[]={0xfe,0,0};CHECK(parse_hid_report(std::as_bytes(std::span(long_item)),noop).code==Error::unsupported);
    // Large button group: count 2048, usages given as a range, no per-button allocation.
    constexpr std::uint8_t big[]={0x05,9,0x19,1,0x2a,0,8,0x15,0,0x25,1,0x75,1,0x96,0,8,0x81,2};
    CHECK(parse_hid_report(std::as_bytes(std::span(big)),[](void*,const HidField& f,std::span<const HidUsageRange> u)noexcept{CHECK(f.count==2048&&hid_usage_at(u,2047)==0x90800);return true;}));
    // Independent offsets for report kinds/IDs and push/pop.
    constexpr std::uint8_t ids[]={0x85,1,0x75,8,0x95,1,0x25,127,0x81,2,0xa4,0x85,2,0x75,16,0x81,2,0xb4,0x91,2,0x81,2};
    unsigned n=0;CHECK(parse_hid_report(std::as_bytes(std::span(ids)),[](void* p,const HidField& f,std::span<const HidUsageRange>)noexcept{auto& n=*static_cast<unsigned*>(p);if(n==0)CHECK(f.report_id==1&&f.bit_offset==0);if(n==1)CHECK(f.report_id==2&&f.bit_size==16&&f.bit_offset==0);if(n==2)CHECK(f.report_id==1&&f.kind==HidReportKind::output&&f.bit_offset==0);if(n==3)CHECK(f.report_id==1&&f.kind==HidReportKind::input&&f.bit_offset==8);++n;return true;},&n));CHECK(n==4);
    // Exercise every bit alignment/width on a fixed-size report.
    for(unsigned bit=0;bit<8;++bit)for(unsigned width=1;width<=32;++width){HidField f{HidReportKind::output,0,bit,width,1,2,0,(std::int64_t(1)<<width)-1};std::array<std::byte,8> b{};auto v=f.logical_max/3;CHECK(hid_write_value(b,f,0,v));CHECK(hid_read_value(b,f,0)==v);}
    // Batch result must match scalar decode for every width, offset and signedness.
    std::array<std::byte,140> batch{};std::array<std::int64_t,33> values{};
    unsigned rng=123;for(auto& b:batch){rng=rng*1664525u+1013904223u;b=std::byte(rng>>24);}batch[0]=std::byte{19};
    for(unsigned bit=0;bit<8;++bit)for(unsigned width=1;width<=32;++width)for(bool sign:{false,true}){
        HidField f{HidReportKind::input,19,bit,width,33,2,sign?-1:0,INT64_MAX};
        CHECK(hid_read_values(batch,f,values)==33);for(unsigned i=0;i<33;++i)CHECK(hid_read_value(batch,f,i)==values[i]);
        CHECK(!hid_read_values(batch,f,std::span{values}.first(32)));CHECK(!hid_read_values(std::span{batch}.first(1),f,values));
    }
    HidDevice device;HidDecoder decoder;CHECK(!decoder.init(device));CHECK(!decoder.initialized());CHECK(decoder.capacity()==0);CHECK(!decoder.decode({},{}));CHECK(!decoder.shutdown());
    std::puts("HID parser/codec PASS");
}
