#pragma once
#include <uwf/virtual_joystick.hpp>
#if UWF_GAMEPAD
#include <uwf/gamepad_mapping.hpp>
#endif
namespace uwf {
using VirtualDeviceId=std::uint64_t;
struct VirtualDeviceInfo {VirtualDeviceId id{};std::string_view name{};JoystickInfo joystick{};};
using VirtualDeviceVisitor=bool(*)(void*,const VirtualDeviceInfo&) noexcept;
// Application-local inventory. Borrowed sources must outlive registration;
// no polling, shared/global state or OS driver. Mutating callbacks are forbidden.
// Reattaching a source invalidates its old ID. Remove stale entries explicitly.
class VirtualJoystickRegistry {
    struct Entry {
        VirtualJoystick* source{};
        VirtualDeviceId id{};
        std::uint64_t generation{};
    };
    detail::Buffer<Entry,4> entries_;
    VirtualDeviceId next_=1;
    static bool current(const Entry& e) noexcept{return e.source->attached()&&e.source->generation()==e.generation;}
public:
    [[nodiscard]] Status reserve(std::size_t n) noexcept{return entries_.reserve(n)?Status{}:Status{Error::out_of_memory};}
    [[nodiscard]] Result<VirtualDeviceId> add(VirtualJoystick& source) noexcept {
        if(!source.attached())return std::unexpected(Status{Error::not_ready});
        for(auto& e:entries_.view())if(e.source==&source)return std::unexpected(Status{Error::already_initialized});
        if(!next_)return std::unexpected(Status{Error::id_exhausted});
        const auto id=next_;
        if(!entries_.push({&source,id,source.generation()}))return std::unexpected(Status{Error::out_of_memory});
        ++next_;return id;
    }
    [[nodiscard]] Status remove(VirtualDeviceId id) noexcept {
        for(std::size_t i=0;i<entries_.size();++i)if(entries_[i].id==id){entries_.erase(i);return {};}
        return {Error::invalid_argument};
    }
    [[nodiscard]] Result<VirtualJoystick*> find(VirtualDeviceId id)const noexcept {
        for(auto& e:entries_.view())if(e.id==id){if(!current(e))return std::unexpected(Status{Error::not_ready});return e.source;}
        return std::unexpected(Status{Error::invalid_argument});
    }
    [[nodiscard]] Status enumerate(VirtualDeviceVisitor visitor,void* context=nullptr)const noexcept {
        if(!visitor)return {Error::invalid_argument};
        for(auto& e:entries_.view())if(current(e)){
            VirtualDeviceInfo info{e.id,e.source->name(),*e.source->info()};
            if(!visitor(context,info))break;
        }
        return {};
    }
    [[nodiscard]] Status open(VirtualDeviceId id,Joystick& joystick)const noexcept {
        auto source=find(id);return source?joystick.open(**source):source.error();
    }
#if UWF_GAMEPAD
    [[nodiscard]] Result<GamepadState> read(VirtualDeviceId id,const PreparedGamepadMapping& mapping)const noexcept {
        auto source=find(id);if(!source)return std::unexpected(source.error());
        auto& s=**source;return mapping.read(s.button_view(),s.axis_view(),s.packet(),s.hat_view());
    }
#endif
};
}
