/* desktop_update.h — what `main` does for the updater; the menus use port/update.h. */
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/* The first call in main. Nonzero: this process was a step of an update, or the
 * update restarted the game; return `*code` at once. */
int desktop_update_startup(int argc, char **argv, int *code);

/* The game's first pictures are on the screen, so this version works. */
void desktop_update_started(void);

/* The last call in main, with everything saved and closed: starts the new version
 * when the player asked for it. Returns the exit code. */
int desktop_update_finish(int code);

#ifdef __cplusplus
}
#endif
