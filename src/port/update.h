/* update.h — a newer version of this game, as the menus show and ask for it.
 *
 * Every call returns at once and is made on the main thread. The game installs the
 * new version itself (platform/game_update.cpp); the browser always runs the newest. */
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    PC_UPDATE_IDLE = 0, /* nobody asked, or a check the player did not ask for failed */
    PC_UPDATE_CHECKING,
    PC_UPDATE_CURRENT,
    PC_UPDATE_AVAILABLE,
    PC_UPDATE_DOWNLOADING,
    PC_UPDATE_PREPARING,
    PC_UPDATE_READY, /* pc_update_restart() */
    PC_UPDATE_FAILED,
} PcUpdateState;

/* Whether this build has anything to do with updates at all. */
int pc_update_offered(void);

/* Once, when the game starts: looks for a version if the player lets it. */
void pc_update_start(void);

/* Once a frame: everything below changes only here. */
void pc_update_tick(void);

PcUpdateState pc_update_state(void);

/* The newer version, "1.2.3", when there is one; else "". */
const char *pc_update_latest(void);

/* What a player reads: the state as a sentence, the new version's notes, and why
 * the game cannot install it itself. Each may be "". */
const char *pc_update_line(void);
const char *pc_update_notes(void);
const char *pc_update_by_hand(void);

/* The player's presses. */
void pc_update_check_now(void);
void pc_update_install(void);
/* At PC_UPDATE_READY: into the new version. Nonzero when the game is to close now. */
int pc_update_restart(void);

#ifdef __cplusplus
}
#endif
