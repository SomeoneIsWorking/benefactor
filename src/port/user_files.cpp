#include "port/user_files.h"

#include "common/log.h"
#include "common/version.h"
#include "port/file_writer.h"
#include "port/launcher_host.h"

#include <lucent/platform.h>

#include <cstdio>
#include <filesystem>
#include <string>

#ifdef BENEFACTOR_WEB
#include <emscripten.h>
#endif

namespace {

void saved(const std::filesystem::path &path, bool written) {
    if (written) {
        pc_user_files_written();
    } else {
        benefactor_log_write(BENEFACTOR_LOG_ERROR, "files", "cannot write %s",
                             path.string().c_str());
    }
}

#ifndef BENEFACTOR_WEB
benefactor::FileWriter s_writer(saved);
#endif

} // namespace

extern "C" void pc_user_file(const char *leaf, char *path, size_t capacity) {
    std::filesystem::path found(leaf);
    std::error_code status;
    if (pc_launcher_keeps_files() != 0 || !std::filesystem::exists(found, status)) {
        std::string error;
        const auto directory = lucent::platform::user_data_directory(BENEFACTOR_APP_NAME);
        if (directory && lucent::platform::ensure_user_data_directory(*directory, error)) {
            found = *directory / leaf;
        } else if (directory) {
            benefactor_log_write(BENEFACTOR_LOG_ERROR, "files", "cannot use %s: %s",
                                 directory->string().c_str(), error.c_str());
        }
    }
    (void)std::snprintf(path, capacity, "%s", found.string().c_str());
}

extern "C" void pc_user_file_save(const char *path, const char *text) {
#ifdef BENEFACTOR_WEB
    /* A browser's files are in memory: there is no disk to wait for. */
    saved(path, benefactor::FileWriter::replace(path, text));
#else
    s_writer.write(path, text);
#endif
}

extern "C" void pc_user_files_flush(void) {
#ifndef BENEFACTOR_WEB
    s_writer.flush();
#endif
}

extern "C" void pc_user_files_written(void) {
#ifdef BENEFACTOR_WEB
    MAIN_THREAD_ASYNC_EM_ASM({ benefactorWebKeepFiles(); });
#endif
}
