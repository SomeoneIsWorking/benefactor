/* update_page.h — the pause menu's UPDATES page: the new version's notes, one row
 * that acts on it, and whether the game looks by itself. pause_menu.c opens and
 * leaves it like its other pages. */
#pragma once

#include "port/pause_menu_view.h"

#include <stddef.h>

#define PC_UPDATE_PAGE_ROWS 3

/* Fill `rows` and the `text` above them, and return how many rows there are.
 * Installing ends in a restart, so without `may_restart` (a level is running) the
 * row waits. */
int pc_update_page_rows(PcPauseRow *rows, int may_restart, char *text, size_t capacity);

/* Fire on a row. Nonzero: go back. */
int pc_update_page_select(int row, int may_restart);

/* Left or right on a row; neither ever starts an update. */
void pc_update_page_cycle(int row);

/* Whether the game closes now, to start again as the new version: the player asked
 * for it here and it is ready. */
int pc_update_page_restarts(void);

/* The player left the page: an update still becomes ready, and waits for RESTART. */
void pc_update_page_left(void);
