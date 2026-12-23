/* The page always serves the newest version, so there is nothing to look for. */
#include "port/update.h"

extern "C" int pc_update_offered(void) {
    return 0;
}

extern "C" void pc_update_check_now(void) {
}
