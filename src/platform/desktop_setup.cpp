/* desktop_setup.cpp — desktop entry into the shared setup flow.
 *
 * The window, picker, and persistence are all owned elsewhere: the setup-ui
 * screen draws the in-app UI, SDL's native file chooser selects the images,
 * and setup_flow applies the shipped disk identity before publishing. */
#include "platform/desktop_setup.h"

#include "platform/desktop_update.h"
#include "platform/disk_identity.h"
#include "platform/setup_flow.h"

#include "common/log.h"
#include "common/version.h"

#include <SDL3/SDL.h>
#include <lucent/platform.h>

#include <array>
#include <condition_variable>
#include <filesystem>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace {

std::optional<std::filesystem::path> user_data_directory() {
    auto directory = lucent::platform::user_data_directory(BENEFACTOR_APP_NAME);
    if (!directory) {
        return std::nullopt;
    }
    std::string error;
    if (!lucent::platform::ensure_user_data_directory(*directory, error)) {
        return std::nullopt;
    }
    return directory;
}

struct DialogResult {
    std::mutex mutex;
    std::condition_variable condition;
    bool complete = false;
    std::vector<std::filesystem::path> paths;
};

void SDLCALL dialog_callback(void *userdata, const char *const *filelist, int) {
    auto &result = *static_cast<DialogResult *>(userdata);
    std::lock_guard lock(result.mutex);
    if (filelist == nullptr) {
        benefactor_log_write(BENEFACTOR_LOG_ERROR, "setup", "the file chooser failed: %s",
                             SDL_GetError());
    } else {
        for (const char *const *path = filelist; *path != nullptr; ++path) {
            // SDL names files in UTF-8 on every platform.
            const std::string_view name = *path;
            result.paths.emplace_back(std::u8string(name.begin(), name.end()));
        }
        benefactor_log_write(BENEFACTOR_LOG_INFO, "setup", "the file chooser returned %zu file(s)",
                             result.paths.size());
    }
    result.complete = true;
    result.condition.notify_one();
}

/* SDL delivers the chooser result on the thread that pumps events, which is
 * this one; the wait below is therefore a pump loop, not a blocking join. */
void request_selection(benefactor::platform::SetupDeliver deliver) {
    auto result = std::make_shared<DialogResult>();
    constexpr SDL_DialogFileFilter filter = {"Disk images or one ZIP archive", "*"};
    SDL_ShowOpenFileDialog(dialog_callback, result.get(), nullptr, &filter, 1, nullptr, true);
    while (true) {
        {
            std::unique_lock lock(result->mutex);
            if (result->complete) {
                break;
            }
        }
        SDL_PumpEvents();
        SDL_Delay(10);
    }
    deliver(result->paths);
}

/* The game cannot start and there is no screen to say it on: a player who started
 * it from a folder sees no log, so the reason also gets a box of its own. */
int cannot_start(const std::string &reason, bool may_show) {
    benefactor_log_write(BENEFACTOR_LOG_ERROR, "setup", "cannot start: %s", reason.c_str());
    if (!may_show) {
        return 0;
    }
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Benefactor cannot start", reason.c_str(),
                             nullptr);
    return 0;
}

/* The C caller is handed `const char *` and keeps them for the rest of the run,
 * so the strings behind them have to outlive this call. One owner holds them,
 * named once, rather than a separate hidden array per path through the
 * function: two owners for one set of three disks is two chances to hand out a
 * pointer into the wrong one. */
std::array<std::string, 3> &disk_paths() {
    static std::array<std::string, 3> paths;
    return paths;
}

void publish(const char **disks, const std::array<std::string, 3> &chosen) {
    std::array<std::string, 3> &paths = disk_paths();
    for (std::size_t index = 0; index < paths.size(); ++index) {
        paths[index] = chosen[index];
        disks[index] = paths[index].c_str();
    }
}

} // namespace

extern "C" int desktop_named_disks(const char *const *named, const char **disks) {
    std::array<std::filesystem::path, 3> paths;
    for (std::size_t index = 0; index < paths.size(); ++index) {
        paths[index] = named[index] != nullptr ? named[index] : "";
    }
    std::string error;
    if (!benefactor::platform::arrange_set(paths, error)) {
        benefactor_log_write(BENEFACTOR_LOG_ERROR, "setup", "%s", error.c_str());
        return 0;
    }
    publish(disks, {paths[0].string(), paths[1].string(), paths[2].string()});
    return 1;
}

extern "C" int desktop_setup_disks(const char **disks, int capacity, int may_ask) {
    if (disks == nullptr || capacity < 3) {
        return 0;
    }
    const auto directory = user_data_directory();
    if (!directory) {
        return cannot_start("The folder for its settings and disks could not be made.",
                            may_ask != 0);
    }

    const auto &store_root = *directory;
    std::array<std::filesystem::path, 3> committed;
    std::string error;
    if (benefactor::platform::committed_disks(store_root, committed, error)) {
        publish(disks, {committed[0].string(), committed[1].string(), committed[2].string()});
        return 1;
    }

    if (may_ask == 0) {
        return cannot_start("no disks were given and none are set up", false);
    }
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        return cannot_start(SDL_GetError(), true);
    }

    auto flow = benefactor::platform::run_setup_flow(request_selection, *directory / "setup",
                                                     store_root, desktop_update_started);
    if (!flow.opened) {
        return cannot_start(flow.error, true);
    }
    if (!flow.ok) {
        return 0;
    }
    publish(disks, {flow.disks[0].string(), flow.disks[1].string(), flow.disks[2].string()});
    return 1;
}
