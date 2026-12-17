#include <uwf/monitor_control.hpp>
#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <physicalmonitorenumerationapi.h>
#include <highlevelmonitorconfigurationapi.h>
#include <memory>
namespace {
using namespace uwf;
Status last() noexcept{return {Error::native_failure,GetLastError()};}
struct Physical {
    PHYSICAL_MONITOR local[2]{};std::unique_ptr<PHYSICAL_MONITOR[]> heap;PHYSICAL_MONITOR* data=local;DWORD count{};bool acquired{};
    Status open(std::uintptr_t display) noexcept {
        if(!GetNumberOfPhysicalMonitorsFromHMONITOR(reinterpret_cast<HMONITOR>(display),&count))return last();if(!count)return {Error::unsupported};
        if(count>2){heap.reset(new(std::nothrow) PHYSICAL_MONITOR[count]{});if(!heap)return {Error::out_of_memory};data=heap.get();}
        if(!GetPhysicalMonitorsFromHMONITOR(reinterpret_cast<HMONITOR>(display),count,data))return last();acquired=true;return {};
    }
    ~Physical(){if(acquired)DestroyPhysicalMonitors(count,data);}
};
Result<MonitorControlRange> range(HANDLE h,MonitorControl control) noexcept {
    DWORD min=0,cur=0,max=0;BOOL ok=control==MonitorControl::brightness?GetMonitorBrightness(h,&min,&cur,&max):GetMonitorContrast(h,&min,&cur,&max);
    if(!ok)return std::unexpected(last());return MonitorControlRange{static_cast<std::uint32_t>(min),static_cast<std::uint32_t>(cur),static_cast<std::uint32_t>(max)};
}
}
#endif
namespace uwf {
Result<std::uint32_t> physical_monitor_count(std::uintptr_t display) noexcept {if(!display)return std::unexpected(Status{Error::invalid_argument});
#if defined(_WIN32)
    DWORD count=0;if(!GetNumberOfPhysicalMonitorsFromHMONITOR(reinterpret_cast<HMONITOR>(display),&count))return std::unexpected(last());return static_cast<std::uint32_t>(count);
#else
    return std::unexpected(Status{Error::unsupported});
#endif
}
Result<MonitorControlRange> monitor_control(std::uintptr_t display,std::uint32_t index,MonitorControl control) noexcept {
    if(!display||control>MonitorControl::contrast)return std::unexpected(Status{Error::invalid_argument});
#if defined(_WIN32)
    Physical p;if(auto s=p.open(display);!s)return std::unexpected(s);if(index>=p.count)return std::unexpected(Status{Error::invalid_argument});return range(p.data[index].hPhysicalMonitor,control);
#else
    (void)index;return std::unexpected(Status{Error::unsupported});
#endif
}
Status set_monitor_control(std::uintptr_t display,std::uint32_t index,MonitorControl control,std::uint32_t value) noexcept {
    if(!display||control>MonitorControl::contrast)return {Error::invalid_argument};
#if defined(_WIN32)
    Physical p;if(auto s=p.open(display);!s)return s;if(index>=p.count)return {Error::invalid_argument};auto h=p.data[index].hPhysicalMonitor;auto r=range(h,control);if(!r)return r.error();if(value<r->minimum||value>r->maximum)return {Error::invalid_argument};
    if(value==r->current)return {};BOOL ok=control==MonitorControl::brightness?SetMonitorBrightness(h,value):SetMonitorContrast(h,value);return ok?Status{}:last();
#else
    (void)index;(void)value;return {Error::unsupported};
#endif
}
}
