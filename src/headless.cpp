#include "native.hpp"
namespace uwf::detail {
Status NativeOps::init(Platform&) noexcept{return {Error::unsupported};}
void NativeOps::shutdown(Platform&) noexcept{}
Result<std::uintptr_t> NativeOps::create(Platform&,Window,const WindowDesc&) noexcept{return std::unexpected(Status{Error::unsupported});}
Status NativeOps::destroy(Platform&,std::uintptr_t) noexcept{return {Error::unsupported};}
Status NativeOps::resize(Platform&,std::uintptr_t,std::uint32_t,std::uint32_t) noexcept{return {Error::unsupported};}
Status NativeOps::show(Platform&,std::uintptr_t,bool) noexcept{return {Error::unsupported};}
Status NativeOps::title(Platform&,std::uintptr_t,std::string_view) noexcept{return {Error::unsupported};}
Status NativeOps::poll(Platform&) noexcept{return {Error::unsupported};}
void* NativeOps::connection(Platform&) noexcept{return nullptr;}
}
