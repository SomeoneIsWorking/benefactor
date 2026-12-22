/* cheats.h — what makes the game easier than the original, and the pause menu's
 * CHEATS page that offers it: SKIP LEVEL, INVINCIBLE, FALL DAMAGE, UNLOCK ALL LEVELS.
 * All are off until the player asks. */
#pragma once

#include "port/pause_menu_view.h"

enum { PC_FALL_DAMAGE_ORIGINAL = 0, PC_FALL_DAMAGE_LIGHT, PC_FALL_DAMAGE_NONE };

int pc_cheat_fall_damage(void); /* PC_FALL_DAMAGE_* */
int pc_cheat_invincible(void);  /* nothing takes energy (overrides/invincible.c) */

/* Is a level being played that can be skipped? Not on its card, nor in the demo. */
int pc_level_skip_ready(void);
/* End the level as won: it counts as completed, so the next one is open. */
void pc_level_skip(void);

/* The page. pause_menu.c owns the cursor. */
enum { PC_CHEATS_STAY = 0, PC_CHEATS_BACK, PC_CHEATS_SKIP_LEVEL };
int pc_cheats_page_rows(PcPauseRow *rows); /* fills them, returns how many */
int pc_cheats_page_count(void);
/* Fire (dir 0) or left/right (-1/+1) on a row; what the menu does next. */
int pc_cheats_page_select(int row, int dir);
