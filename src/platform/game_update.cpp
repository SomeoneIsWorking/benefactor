/* Everywhere but in the browser: update.h over the shared self-update module, which
 * checks, downloads, replaces and restarts. This gives it Benefactor's names and
 * turns its status into what the menus say. */
#include "platform/game_update.h"

#include "common/log.h"
#include "common/version.h"
#include "port/config.h"
#include "port/frame_accounting.h"
#include "port/update.h"

#ifdef __ANDROID__
#include <SDL3/SDL.h>
#endif
#include <lucent/platform.h>
#include <self_update/self_update.h>

#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <utility>

namespace {

using self_update::Step;

/* This many pictures in, the game is running. */
constexpr std::uint32_t kWorkingPictures = 50;

/* What it is called inside a ZIP. */
constexpr const char *kProgram =
#ifdef __APPLE__
    "Benefactor";
#else
    "benefactor-pc.exe";
#endif

constexpr const char *kAsset =
#ifdef _WIN32
    "Benefactor-windows-x86_64.zip";
#elif defined(__APPLE__)
    "Benefactor-macos-arm64.zip";
#elif defined(__ANDROID__)
        "Benefactor-arm64-v8a-release.apk";
#else
        "Benefactor-x86_64.AppImage";
#endif

/* Main-thread state, renewed by pc_update_tick(). */
struct Shown {
    PcUpdateState state = PC_UPDATE_IDLE;
    std::string latest;
    std::string line;
    std::string notes;
    std::string by_hand;
};

std::unique_ptr<self_update::Updater> s_updater;
Shown s_shown;

std::string releases_api() {
    std::array<char, 128> address{};
    pc_cfg_show("update_api", address.data(), static_cast<int>(address.size()), nullptr);
    return address.data();
}

/* Empty when there is none; then every start asks. */
std::filesystem::path state_directory() {
#ifdef __ANDROID__
    const char *own = SDL_GetAndroidInternalStoragePath();
    return own != nullptr ? own : "";
#else
    std::string error;
    const auto directory = lucent::platform::user_data_directory(BENEFACTOR_APP_NAME);
    return directory && lucent::platform::ensure_user_data_directory(*directory, error)
               ? *directory
               : std::filesystem::path{};
#endif
}

self_update::Options options() {
    self_update::Options wanted;
    wanted.product = "Benefactor";
    wanted.repository = "SomeoneIsWorking/benefactor";
    wanted.version = pc_version();
    wanted.asset = kAsset;
    wanted.keys = {BENEFACTOR_UPDATE_KEYS};
    wanted.program = kProgram;
#ifdef BENEFACTOR_RELEASE_BUILD
    wanted.release_build = true;
#endif
    if (const std::string api = releases_api(); !api.empty()) {
        wanted.api = api;
    }
    wanted.state_dir = state_directory();
    return wanted;
}

std::string failure(const self_update::Status &status) {
    return (status.newest.empty() ? "CHECK FAILED: " : "UPDATE FAILED: ") + status.error;
}

/* The state and its sentence. */
void describe(const self_update::Status &status, Shown &shown) {
    const std::string own = pc_version();
    switch (status.step) {
    case Step::Idle:
        shown.state = PC_UPDATE_IDLE;
        if (!status.returned_from.empty()) {
            shown.line = "VERSION " + status.returned_from + " DID NOT START: " + own + " IS BACK";
        }
        break;
    case Step::Checking:
        shown.state = PC_UPDATE_CHECKING;
        shown.line = "CHECKING FOR UPDATES...";
        break;
    case Step::Current:
        shown.state = PC_UPDATE_CURRENT;
        shown.line = "UP TO DATE (v" + own + ")";
        break;
    case Step::Available:
        shown.state = PC_UPDATE_AVAILABLE;
        shown.line = "VERSION " + status.newest + " IS OUT";
        break;
    case Step::Downloading:
        shown.state = PC_UPDATE_DOWNLOADING;
        shown.line = "DOWNLOADING " + status.newest + ": " +
                     std::to_string(std::lround(status.fraction * 100)) + "%";
        break;
    case Step::Preparing:
        shown.state = PC_UPDATE_PREPARING;
        shown.line = "TRYING OUT " + status.newest + "...";
        break;
    case Step::Ready:
        shown.state = PC_UPDATE_READY;
        shown.line = "VERSION " + status.newest + " IS READY";
        break;
    case Step::Failed:
        shown.state = PC_UPDATE_FAILED;
        shown.line = failure(status);
        break;
    }
}

} // namespace

extern "C" int game_update_startup(int argc, char **argv, int *code) {
#ifdef __ANDROID__
    if (!self_update::attach_android(SDL_GetAndroidJNIEnv(), SDL_GetAndroidActivity())) {
        benefactor_log_write(BENEFACTOR_LOG_WARNING, "update",
                             "this build cannot reach the installer");
    }
#endif
    const auto ended = self_update::startup(argc, argv, pc_version());
    *code = ended.value_or(0);
    return ended.has_value() ? 1 : 0;
}

extern "C" void game_update_started(void) {
    self_update::confirm_started();
}

extern "C" int game_update_finish(int code) {
    s_updater.reset();
    return self_update::finish(code);
}

extern "C" int pc_update_offered(void) {
    return 1;
}

extern "C" void pc_update_start(void) {
    if (s_updater) {
        return;
    }
    s_updater = std::make_unique<self_update::Updater>(options());
    if (pc_cfg_bool("update_check", 1)) {
        s_updater->check_quietly();
    }
}

extern "C" void pc_update_tick(void) {
    if (pc_presented_frame_num() >= kWorkingPictures) {
        game_update_started();
    }
    if (!s_updater) {
        return;
    }
    const self_update::Status status = s_updater->status();
    Shown shown;
    describe(status, shown);
    shown.latest = shown.state == PC_UPDATE_CURRENT ? "" : status.newest;
    shown.notes = status.notes;
    shown.by_hand = status.not_installable;
    s_shown = std::move(shown);
}

extern "C" PcUpdateState pc_update_state(void) {
    return s_shown.state;
}

extern "C" const char *pc_update_latest(void) {
    return s_shown.latest.c_str();
}

extern "C" const char *pc_update_line(void) {
    return s_shown.line.c_str();
}

extern "C" const char *pc_update_notes(void) {
    return s_shown.notes.c_str();
}

extern "C" const char *pc_update_by_hand(void) {
    return s_shown.by_hand.c_str();
}

extern "C" void pc_update_check_now(void) {
    if (s_updater) {
        s_updater->check_now();
    }
}

extern "C" void pc_update_install(void) {
    if (s_updater) {
        s_updater->update();
    }
}

extern "C" int pc_update_restart(void) {
    if (!s_updater) {
        return 0;
    }
    s_updater->restart_when_closed();
#ifdef __ANDROID__
    return 0; /* the system asks the player, and closes the game itself */
#else
    return 1;
#endif
}
