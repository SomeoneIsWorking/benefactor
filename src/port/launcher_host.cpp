#include "port/launcher_host.h"

#include "common/log.h"
#include "common/version.h"
#include "port/config.h"
#include "port/save_import.h"

#include <lucent/platform.h>

#include <filesystem>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace {

std::string_view environment(const char *name) {
    return pc_cfg_host_variable(name);
}

/* Where the player's own saves may be, newest place first. */
std::vector<std::filesystem::path> own_folders(const std::filesystem::path &data) {
    std::vector<std::filesystem::path> folders;
    if (const auto usual = lucent::platform::user_data_directory(BENEFACTOR_APP_NAME)) {
        folders.push_back(*usual);
    }
    folders.push_back(data); /* 0.6.5 and 0.6.6 left out the folder's own name */
    /* Up to 0.5.5 they lay where the game was started: mostly beside it, or at home. */
    std::error_code problem;
    folders.push_back(std::filesystem::current_path(problem));
    if (const auto program = lucent::platform::executable_path()) {
        folders.push_back(program->parent_path());
    }
    for (const char *home : {"HOME", "USERPROFILE"}) {
        if (!environment(home).empty()) {
            folders.emplace_back(environment(home));
        }
    }
    return folders;
}

void bring_own_saves(const std::filesystem::path &data,
                     const std::vector<std::filesystem::path> &own) {
    std::string error;
    const auto from = benefactor::saves::import(data / BENEFACTOR_APP_NAME, own, error);
    if (!error.empty()) {
        benefactor_log_write(BENEFACTOR_LOG_ERROR, "files", "the player's saves: %s",
                             error.c_str());
    } else if (!from.empty()) {
        benefactor_log_write(BENEFACTOR_LOG_INFO, "files", "copied the saves of %s",
                             from.string().c_str());
    }
}

} // namespace

extern "C" int pc_launcher_active(void) {
    return environment("RECOMPLAUNCHER") == "1" ? 1 : 0;
}

extern "C" int pc_launcher_keeps_files(void) {
    return std::filesystem::path(environment("RECOMPLAUNCHER_DATA")).is_absolute() ? 1 : 0;
}

extern "C" void pc_launcher_adopt(void) {
    const std::string data(environment("RECOMPLAUNCHER_DATA"));
    if (pc_launcher_keeps_files() != 0) {
        const auto own = own_folders(data);
        (void)lucent::platform::set_user_data_directory(data);
        bring_own_saves(data, own);
    } else if (!data.empty()) {
        benefactor_log_write(BENEFACTOR_LOG_ERROR, "files",
                             "RECOMPLAUNCHER_DATA is not an absolute path: %s", data.c_str());
    }
    if (pc_launcher_active() != 0 && environment("RECOMPLAUNCHER_MODE") == "bigpicture") {
        pc_cfg_set("fullscreen", "true"); /* this session; the player's own setting stays */
    }
}
