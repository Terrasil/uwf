#include <tpl/opengl.hpp>
namespace tpl::gl {
Status Context::create(NativeHandle,Config) noexcept{return {Error::unsupported};}
Status Context::destroy() noexcept{return {Error::not_initialized};}
Status Context::make_current() noexcept{return {Error::not_initialized};}
Status Context::release_current() noexcept{return {Error::not_initialized};}
Status Context::swap() noexcept{return {Error::not_initialized};}
Status Context::swap_interval(int) noexcept{return {Error::not_initialized};}
Status Context::resize(std::uint32_t,std::uint32_t) noexcept{return {Error::not_initialized};}
Proc Context::proc(const char*) const noexcept{return nullptr;}
}
