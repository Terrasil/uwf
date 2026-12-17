#include <uwf/platform.hpp>
#include <array>
#include <cstdlib>
#include <iostream>
#include <type_traits>

#define CHECK(x) do { if (!(x)) { std::cerr << "FAIL " << __LINE__ << ": " << #x << '\n'; std::abort(); } } while (0)

using namespace uwf;

struct ErrorCapture {
    Platform* platform{};
    std::array<AsyncError, 4> errors{};
    std::size_t count{};
    std::thread::id thread{};
    Error reentry{};
};

static void capture(void* context, AsyncError e) noexcept {
    auto& out = *static_cast<ErrorCapture*>(context);
    CHECK(out.count < out.errors.size());
    out.errors[out.count++] = e;
    out.thread = std::this_thread::get_id();
    // Reentrant poll is explicitly rejected; callback must not mutate native state.
    out.reentry = out.platform->poll().code;
}

int main() {
    static_assert(std::is_trivially_copyable_v<Status>);
    static_assert(std::is_trivially_copyable_v<AsyncError>);
    Platform p;
    ErrorCapture errors{.platform = &p};
    CHECK(p.init({.backend = Backend::headless, .error_handler = capture, .error_context = &errors}));
    CHECK(p.create({.width = 0}).error().code == Error::invalid_argument);
    CHECK(errors.count == 0); // Direct errors are returned, never reported twice.
    auto w = p.create(); CHECK(w);
    CHECK(p.inject({EventType::raw_mouse, *w, 1, 4, 5}));
    CHECK(p.state(*w)->input.dx == 4);
    CHECK(p.update(*w).value());
    CHECK(p.state(*w)->input.dx == 0);

    const auto owner = std::this_thread::get_id();
    std::thread producer([&] {
        CHECK(p.post({CommandType::resize, *w, 0, 0}));
        CHECK(p.post({CommandType::resize, 0, 20, 20}));
        CHECK(p.post({CommandType::resize, *w, 300, 200}));
    });
    producer.join();
    CHECK(errors.count == 0);
    CHECK(p.update(*w).value());
    CHECK(errors.count == 2);
    CHECK(errors.errors[0].status.code == Error::invalid_argument);
    CHECK(errors.errors[0].source == AsyncSource::posted_command);
    CHECK(errors.errors[0].window == *w);
    CHECK(errors.errors[0].command == CommandType::resize);
    CHECK(errors.errors[1].status.code == Error::invalid_window);
    CHECK(errors.thread == owner);
    CHECK(errors.reentry == Error::reentrant_call);
    CHECK(p.events().size() == 1 && p.events()[0].type == EventType::resized);
    CHECK(p.snapshot(*w)->width == 300);
    CHECK(p.update(*w).value() && errors.count == 2);
    CHECK(p.post({CommandType::request_close, *w}));
    const auto closed = p.update(*w);
    CHECK(closed.has_value() && !*closed);
    CHECK(p.update(*w).has_value() && !p.update(*w).value());
    CHECK(p.update(0).error().code == Error::invalid_window);
    CHECK(p.shutdown());

    // No handler: a failed async command is returned by this pump only.
    CHECK(p.init({.backend = Backend::headless}));
    w = p.create(); CHECK(w);
    CHECK(p.post({CommandType::resize, *w, 0, 0}));
    CHECK(p.post({CommandType::resize, 0, 1, 1}));
    CHECK(p.post({CommandType::resize, *w, 500, 300}));
    const auto failure = p.update(*w);
    CHECK(!failure && failure.error().code == Error::invalid_argument);
    CHECK(p.snapshot(*w)->width == 500);
    CHECK(p.events().size() == 1);
    CHECK(p.update(*w).value());
    CHECK(errors.count == 2);
    CHECK(p.post({CommandType::destroy, *w}));
    const auto destroyed = p.update(*w);
    CHECK(destroyed.has_value() && !*destroyed);
    CHECK(p.shutdown());
    CHECK(p.update().code == Error::not_initialized);
    std::cout << "error API and update regression tests passed\n";
}
