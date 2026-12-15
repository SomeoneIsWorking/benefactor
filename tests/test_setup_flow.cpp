// The setup flow asks the platform for disks without holding its own lock:
// macOS's modal chooser answers before SDL_ShowOpenFileDialog returns, and the
// answer goes back through SetupFlow::deliver (GitHub issue #1, the freeze on
// clicking the disk button).
#include "platform/setup_flow.h"

#include <SDL3/SDL.h>

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <vector>

using benefactor::platform::SetupDeliver;
using benefactor::platform::SetupFlow;
using benefactor::platform::SetupFlowOptions;

namespace {

// Always checked: the test target builds with the product's flags, where assert is gone.
void require(bool condition, const char *what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL setup flow: %s\n", what);
        std::exit(1);
    }
}

// Enter on the screen while it collects disks is the player's Browse.
void press_browse() {
    SDL_Event event{};
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.key = SDLK_RETURN;
    event.key.down = true;
    require(SDL_PushEvent(&event), "push the Enter key");
}

} // namespace

// NOLINTNEXTLINE(bugprone-exception-escape)
int main(int argc, char **argv) {
    require(argc == 2, "one argument: the scratch directory");
    const std::filesystem::path root(argv[1]);
    std::error_code status;
    std::filesystem::remove_all(root, status);
    std::filesystem::create_directories(root);
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::fprintf(stderr, "SKIP setup flow: %s\n", SDL_GetError());
        return 0;
    }

    int asked = 0;
    SetupFlowOptions options;
    // The answer arrives inside the request, a cancelled choice, as macOS's runModal gives it.
    options.request_selection = [&asked](const SetupDeliver &deliver) {
        ++asked;
        deliver({});
    };
    options.staging_root = root / "staging";
    options.store_root = root / "store";
    options.offscreen = true;
    {
        SetupFlow flow(std::move(options));
        require(flow.open(), "open the offscreen screen");
        for (int expected = 1; expected <= 2; ++expected) {
            press_browse();
            // One step turns the key into a request, the next acts on it.
            for (int step = 0; step < 4 && asked < expected; ++step) {
                require(flow.step(), "the flow keeps running");
            }
            require(asked == expected, "Enter asks the platform for disks");
        }
        require(!flow.accepted(), "a cancelled choice accepts nothing");
    }
    SDL_Quit();
    std::filesystem::remove_all(root, status);
    std::puts("setup flow: the picker answering before it returns leaves the flow running");
    return 0;
}
