/* The page always serves the newest version, so there is nothing to look for. */
#include "port/update.h"

extern "C" int pc_update_offered(void) {
    return 0;
}

extern "C" void pc_update_start(void) {
}

extern "C" void pc_update_tick(void) {
}

extern "C" PcUpdateState pc_update_state(void) {
    return PC_UPDATE_IDLE;
}

extern "C" const char *pc_update_latest(void) {
    return "";
}

extern "C" const char *pc_update_line(void) {
    return "";
}

extern "C" const char *pc_update_notes(void) {
    return "";
}

extern "C" const char *pc_update_by_hand(void) {
    return "";
}

extern "C" void pc_update_check_now(void) {
}

extern "C" void pc_update_install(void) {
}

extern "C" int pc_update_restart(void) {
    return 0;
}
