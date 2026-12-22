#include "port/launcher_host.h"

#include "common/log.h"
#include "port/config.h"

#include <lucent/platform_c.h>

#include <filesystem>
#include <string>
#include <string_view>

namespace {

std::string_view environment(const char *name) {
    return pc_cfg_host_variable(name);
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
    if (!data.empty() && (pc_launcher_keeps_files() == 0 ||
                          lucent_platform_set_user_data_directory(data.c_str()) == 0)) {
        benefactor_log_write(BENEFACTOR_LOG_ERROR, "files",
                             "RECOMPLAUNCHER_DATA is not an absolute path: %s", data.c_str());
    }
    if (pc_launcher_active() != 0 && environment("RECOMPLAUNCHER_MODE") == "bigpicture") {
        pc_cfg_set("fullscreen", "true"); /* this session; the player's own setting stays */
    }
}
