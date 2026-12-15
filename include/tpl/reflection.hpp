#pragma once
#include <tpl/platform.hpp>
#if defined(TPL_REFLECTION) && TPL_REFLECTION
#include <meta>
namespace tpl {
inline constexpr bool reflection_enabled=true;
// Native reflection used only at compile time. No runtime registry or formatting.
template<class E> requires std::is_enum_v<E>
consteval auto enum_values(){
 constexpr auto n=std::meta::enumerators_of(^^E).size();
 std::array<E,n> values{};std::size_t i=0;
 for(auto member:std::meta::enumerators_of(^^E))values[i++]=std::meta::extract<E>(member);
 return values;
}
template<class E> requires std::is_enum_v<E>
consteval bool enum_has(E v){for(auto x:enum_values<E>())if(x==v)return true;return false;}
static_assert(enum_has(EventType::key_down));
}
#else
namespace tpl {inline constexpr bool reflection_enabled=false;}
#endif
