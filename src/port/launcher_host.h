/* launcher_host.h — being started by RecompLauncher, which installs and updates
 * the game and keeps everything it writes in one folder. It says so in the
 * environment (https://github.com/elripalda/RecompLauncher, docs/DEVELOPERS.md). */
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/* RECOMPLAUNCHER=1: the launcher brings new versions, so the game looks for none. */
int pc_launcher_active(void);

/* It gave us a folder for everything we write (RECOMPLAUNCHER_DATA). */
int pc_launcher_keeps_files(void);

/* Once, before anything reads or writes a file of the player's: moves the
 * user-data directory to that folder, with a copy of the player's own saves when it
 * has none (save_import.h), and starts full screen when the player
 * came from the launcher's own full-screen view. */
void pc_launcher_adopt(void);

#ifdef __cplusplus
} /* extern "C" */
#endif
