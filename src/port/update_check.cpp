#include "port/update_check.h"

#include "common/log.h"
#include "common/version.h"

#include <lucent/version.h>

#include <cstdio>
#include <cstring>
#include <mutex>

namespace {

constexpr std::size_t kTagCapacity = 32;
constexpr std::size_t kDetailCapacity = 96;
constexpr std::size_t kLineCapacity = 160;

/* Main-thread state: the UI reads only this. */
PcUpdateState s_state = PC_UPDATE_IDLE;
char s_latest[kTagCapacity] = "";
char s_line[kLineCapacity] = "";
bool s_quiet = false;

/* The hand-off from a fetch thread: one pending result, adopted by the main
 * thread in pc_update_tick(). Storing a result is all a fetch thread does, so no
 * reader ever sees a half-written line. */
std::mutex s_pending_mutex;
bool s_pending = false;
char s_pending_tag[kTagCapacity] = "";
char s_pending_detail[kDetailCapacity] = "";

void copy(char *destination, std::size_t capacity, const char *text) {
    std::snprintf(destination, capacity, "%s", text != nullptr ? text : "");
}

void fail(const char *reason) {
    if (s_quiet) {
        benefactor_log_write(BENEFACTOR_LOG_INFO, "update", "no answer about new versions: %s",
                             reason);
        s_state = PC_UPDATE_IDLE;
        s_line[0] = '\0';
        return;
    }
    s_state = PC_UPDATE_FAILED;
    std::snprintf(s_line, sizeof s_line, "CHECK FAILED: %s", reason);
}

void adopt(bool have_tag, const char *tag, const char *detail) {
    if (!have_tag) {
        fail(detail != nullptr && detail[0] != '\0' ? detail : "no release information");
        return;
    }
    if (!lucent::version::parse(tag).has_value()) {
        /* A tag that is not a version is not a newer release: better to say the
         * check failed than to claim this build is current. */
        fail("the latest release tag is not a version");
        return;
    }
    if (lucent::version::is_newer(tag, pc_version())) {
        s_state = PC_UPDATE_AVAILABLE;
        copy(s_latest, sizeof s_latest, tag[0] == 'v' ? tag + 1 : tag);
        std::snprintf(s_line, sizeof s_line, "VERSION %s IS OUT", s_latest);
        return;
    }
    s_state = PC_UPDATE_CURRENT;
    std::snprintf(s_line, sizeof s_line, "UP TO DATE (v%s)", pc_version());
}

} // namespace

extern "C" void pc_update_begin_checking(int quiet) {
    {
        const std::lock_guard<std::mutex> guard(s_pending_mutex);
        s_pending = false;
    }
    s_quiet = quiet != 0;
    s_state = PC_UPDATE_CHECKING;
    s_latest[0] = '\0';
    copy(s_line, sizeof s_line, "CHECKING FOR UPDATES...");
}

extern "C" void pc_update_report(const char *tag, const char *error) {
    const std::lock_guard<std::mutex> guard(s_pending_mutex);
    s_pending = true;
    copy(s_pending_tag, sizeof s_pending_tag, tag);
    copy(s_pending_detail, sizeof s_pending_detail, error);
}

extern "C" void pc_update_report_refused(int status) {
    char reason[kDetailCapacity];
    if (status == 403 || status == 429) {
        std::snprintf(reason, sizeof reason,
                      "GitHub's hourly limit for this network is used up, try again later");
    } else {
        std::snprintf(reason, sizeof reason, "GitHub answered HTTP %d", status);
    }
    pc_update_report(nullptr, reason);
}

extern "C" void pc_update_tick(void) {
    bool have_tag = false;
    char tag[kTagCapacity];
    char detail[kDetailCapacity];
    {
        const std::lock_guard<std::mutex> guard(s_pending_mutex);
        if (!s_pending) {
            return;
        }
        have_tag = s_pending_tag[0] != '\0';
        copy(tag, sizeof tag, s_pending_tag);
        copy(detail, sizeof detail, s_pending_detail);
        s_pending = false;
    }
    adopt(have_tag, tag, detail);
}

extern "C" PcUpdateState pc_update_state(void) {
    return s_state;
}

extern "C" const char *pc_update_release_url(void) {
    return "https://api.github.com/repos/SomeoneIsWorking/benefactor/releases/latest";
}

extern "C" const char *pc_update_latest(void) {
    return s_latest;
}

extern "C" const char *pc_update_line(void) {
    return s_line;
}

extern "C" const char *pc_update_notes(void) {
    return "";
}

extern "C" const char *pc_update_by_hand(void) {
    return s_state == PC_UPDATE_AVAILABLE ? "DOWNLOAD IT FROM THE GAME'S PAGE ON GITHUB" : "";
}

extern "C" void pc_update_install(void) {
}

extern "C" void pc_update_restart(void) {
}
