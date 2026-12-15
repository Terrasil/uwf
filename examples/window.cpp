#include <tpl/platform.hpp>

int main()
{
    tpl::Platform platform;
    if (!platform.init()) return 1;

    const auto window = platform.create({.title = "tpl"});
    if (!window) {
        (void)platform.shutdown();
        return 1;
    }

    auto frame = platform.update(*window);
    while (frame && *frame) {
        // Render here. Only this idle example waits for native events.
        if (auto status = platform.wait(16); !status) {
            frame = std::unexpected(status);
            break;
        }
        frame = platform.update(*window);
    }

    const auto shutdown = platform.shutdown();
    return frame && shutdown ? 0 : 1;
}
