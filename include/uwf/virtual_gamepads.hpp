#pragma once
#include <uwf/virtual_registry.hpp>
#if UWF_GAMEPAD && UWF_JOYSTICK
namespace uwf {
// Adapter for Gamepads' existing provider API. One explicit virtual inventory;
// does not replace or hook OS gamepads. Slots remain stable until remove/reuse.
class VirtualGamepads {
    struct Entry {VirtualDeviceId id{};PreparedGamepadMapping mapping{};};
    VirtualJoystickRegistry& registry_;
    detail::Buffer<Entry,0> slots_;
    [[nodiscard]] Result<VirtualJoystick*> source(std::uint32_t slot)const noexcept {
        if(slot>=slots_.size())return std::unexpected(Status{Error::invalid_argument});auto id=slots_.view()[slot].id;
        if(!id)return std::unexpected(Status{Error::not_ready});return registry_.find(id);
    }
public:
    explicit VirtualGamepads(VirtualJoystickRegistry& registry)noexcept:registry_(registry){}
    [[nodiscard]] Result<std::uint32_t> add(VirtualDeviceId id,RuntimeGamepadMapping mapping)noexcept{
        auto source=registry_.find(id);if(!source)return std::unexpected(source.error());
        for(const auto& e:slots_.view())if(e.id==id)return std::unexpected(Status{Error::already_initialized});
        auto& v=**source;auto prepared=PreparedGamepadMapping::prepare(mapping,v.button_view(),v.axis_view(),v.hat_view().size());if(!prepared)return std::unexpected(prepared.error());
        for(std::size_t i=0;i<slots_.size();++i)if(!slots_[i].id){slots_[i]={id,*prepared};return static_cast<std::uint32_t>(i);}
        if(slots_.size()>=UINT32_MAX)return std::unexpected(Status{Error::id_exhausted});auto index=static_cast<std::uint32_t>(slots_.size());
        if(!slots_.push({id,*prepared}))return std::unexpected(Status{Error::out_of_memory});return index;
    }
    [[nodiscard]] Status remove(std::uint32_t i)noexcept{
        if(i>=slots_.size()||!slots_[i].id)return {Error::invalid_argument};slots_[i].id=0;return {};
    }
    [[nodiscard]] std::uint32_t count()const noexcept{return static_cast<std::uint32_t>(slots_.size());}
    [[nodiscard]] Result<GamepadState> read(std::uint32_t i)const noexcept {
        if(i>=slots_.size())return std::unexpected(Status{Error::invalid_argument});auto id=slots_.view()[i].id;if(!id)return GamepadState{};
        auto p=registry_.find(id);if(!p){if(p.error().code==Error::not_ready||p.error().code==Error::invalid_argument)return GamepadState{};return std::unexpected(p.error());}
        auto& v=**p;return slots_.view()[i].mapping.read(v.button_view(),v.axis_view(),v.packet(),v.hat_view());
    }
    // Adapter, registry and registered sources must outlive Gamepads provider use.
    [[nodiscard]] Status bind(Gamepads& gamepads)noexcept {
        return gamepads.init_provider(this,
            [](void* p)noexcept{return static_cast<VirtualGamepads*>(p)->count();},
            [](void* p,std::uint32_t i)noexcept{return static_cast<VirtualGamepads*>(p)->read(i);},
            [](void* p,std::uint32_t i,std::uint16_t l,std::uint16_t h)noexcept->Status{auto v=static_cast<VirtualGamepads*>(p)->source(i);return v?(*v)->rumble(l,h):v.error();},
            [](void* p,std::uint32_t i,std::span<NativeButton> out)noexcept->Result<std::size_t>{auto v=static_cast<VirtualGamepads*>(p)->source(i);if(!v)return std::unexpected(v.error());return (*v)->buttons(out);});
    }
};
}
#endif
