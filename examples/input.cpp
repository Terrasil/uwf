#include <tpl/platform.hpp>
#if TPL_GAMEPAD
#include <tpl/gamepad.hpp>
#endif
#include <cstdio>
#include <chrono>
#include <vector>

namespace {
void report(const char* operation, tpl::Status status)
{
    std::fprintf(stderr, "%s failed: code=%u native=%lld\n", operation,
                 static_cast<unsigned>(status.code), static_cast<long long>(status.native));
}
}

int main()
{
    // Diagnostic output belongs to this example, never to the library.
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    std::puts("tpl input demo: click inside the window, press keys or mouse buttons; Escape closes.");
    tpl::Platform p;
    if (const auto status = p.init({.event_mode = tpl::EventMode::hybrid}); !status) {
        report("init", status); return 1;
    }
    const auto w = p.create({.title = "tpl input", .width = 1280, .height = 720});
    if (!w) { report("create", w.error()); (void)p.shutdown(); return 1; }
    std::puts("Window created. Waiting for input...");
#if TPL_GAMEPAD
    tpl::Gamepads pads;
    const auto pad_init = pads.init();
    const bool pads_available = static_cast<bool>(pad_init);
    if (!pads_available) report("gamepads.init", pad_init);
    auto next_scan = std::chrono::steady_clock::now();
    std::vector<tpl::GamepadState> previous;
#endif
    bool quit = false;
    int previous_x = 0, previous_y = 0;
    bool ok = true;
    for (;;) {
        const auto frame = p.update(*w);
        if (!frame) { report("update", frame.error()); ok=false; break; }
        if (!*frame) { std::puts("Window close requested."); break; }
        const auto state = p.state_view(*w);
        if (!state) { report("state_view", state.error()); ok=false; break; }
        const auto& input = (*state)->input;
        for (const auto& e : p.events()) {
            switch (e.type) {
            case tpl::EventType::key_down:
                std::printf("Key down: %u (native %lld)\n", e.code, static_cast<long long>(e.native));
                if (e.code == static_cast<unsigned>(tpl::Key::escape)) quit = true;
                break;
            case tpl::EventType::key_up:
                std::printf("Key up: %u (native %lld)\n", e.code, static_cast<long long>(e.native)); break;
            case tpl::EventType::mouse_down:
                std::printf("Button %u down at (%d, %d)\n", e.code, e.a, e.b); break;
            case tpl::EventType::mouse_up:
                std::printf("Button %u up at (%d, %d)\n", e.code, e.a, e.b); break;
            case tpl::EventType::focus_gained: std::puts("Focus gained"); break;
            case tpl::EventType::focus_lost: std::puts("Focus lost"); break;
            case tpl::EventType::text: std::printf("Text code unit: %u\n", e.code); break;
            default: break;
            }
        }
        if (input.x != previous_x || input.y != previous_y) {
            std::printf("Cursor: (%d, %d)\n", input.x, input.y);
            previous_x = input.x; previous_y = input.y;
        }
        if (quit || input.key(tpl::Key::escape)) break;
        if (input.wheel_y || input.wheel_x)
            std::printf("Wheel: %lld %lld\n", (long long)input.wheel_x, (long long)input.wheel_y);
#if TPL_GAMEPAD
        if (pads_available) {
            // Discovery is deliberately throttled; sampling and discovery are separate.
            const auto now = std::chrono::steady_clock::now();
            if (now >= next_scan) {
                if (const auto status = pads.refresh(); !status) report("gamepads.refresh", status);
                next_scan = now + std::chrono::seconds(1);
            }
            previous.resize(pads.count());
            for (std::uint32_t n=0; n<pads.count(); ++n) {
                const auto pad = pads.read(n);
                if (!pad) continue; // application may report pad.error()
                if (pad->connected != previous[n].connected)
                    std::printf("Pad %u %s\n",n,pad->connected?"connected":"disconnected");
                if (pad->pressed(tpl::PadButton::a, previous[n]))
                    std::printf("Pad %u A pressed\n", n);
                if (pad->released(tpl::PadButton::a, previous[n]))
                    std::printf("Pad %u A released\n", n);
                if (pad->connected && pad->packet != previous[n].packet) {
                    std::printf("Pad %u sticks (%d,%d) (%d,%d), triggers %u %u\n",n,
                        int(pad->lx),int(pad->ly),int(pad->rx),int(pad->ry),unsigned(pad->lt),unsigned(pad->rt));
                }
                previous[n]=*pad;
            }
        }
#endif
        // Render here. Demo-only idle wait; omit in a continuously rendering game.
        if (const auto status = p.wait(8); !status) { report("wait", status); ok=false; break; }
    }
#if TPL_GAMEPAD
    pads.shutdown();
#endif
    const auto stopped=p.shutdown();
    if (!stopped) report("shutdown", stopped);
    std::puts("tpl input demo stopped.");
    return ok && stopped ? 0 : 1;
}
