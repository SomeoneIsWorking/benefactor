/* user_files.h — where the player's settings, progress and saved states are kept:
 * the system's user-data directory for this product, wherever it is started. */
#pragma once

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The path of the file or directory `leaf`. One already in the current directory
 * is used where it is: that is where they were kept up to 0.5.5. A launcher that
 * gave us a folder gets everything there instead (launcher_host.h). Without a
 * user-data directory (Android, which starts in its private storage) it is the
 * current directory too. */
void pc_user_file(const char *leaf, char *path, size_t capacity);

/* Call after writing one. A browser only keeps files it is told to. */
void pc_user_files_written(void);

#ifdef __cplusplus
} /* extern "C" */
#endif
