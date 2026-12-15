#pragma once
#include <tpl/platform.hpp>
namespace tpl::dialog {
enum class Buttons : std::uint8_t { ok, ok_cancel, yes_no, yes_no_cancel };
enum class Choice : std::uint8_t { ok, cancel, yes, no };
enum class Icon : std::uint8_t { none, information, warning, error, question };
struct Message {std::string_view title{},text{};Buttons buttons=Buttons::ok;Icon icon=Icon::none;};
// Modal, explicit call only. Must run on UI/owner thread. Never used for library errors.
[[nodiscard]] Result<Choice> message(NativeHandle owner,Message) noexcept;
[[nodiscard]] inline Result<Choice> message(Platform& p,Window w,Message m) noexcept {auto h=p.native_handle(w);return h?message(*h,m):Result<Choice>(std::unexpected(h.error()));}
enum class FileMode : std::uint8_t { open, save, directory };
struct FileOptions {FileMode mode=FileMode::open;std::string_view title{};bool multiple=false;};
using PathVisitor=bool(*)(void*,std::string_view) noexcept;
// Returns false for user cancellation; successful selections are delivered as transient UTF-8 paths.
[[nodiscard]] Result<bool> file(NativeHandle owner,FileOptions,PathVisitor,void* context=nullptr) noexcept;
[[nodiscard]] inline Result<bool> file(Platform& p,Window w,FileOptions f,PathVisitor visitor,void* context=nullptr) noexcept {auto h=p.native_handle(w);return h?file(*h,f,visitor,context):Result<bool>(std::unexpected(h.error()));}
}
