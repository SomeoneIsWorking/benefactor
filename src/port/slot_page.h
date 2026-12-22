/* slot_page.h — the pause menu's SAVE STATE and LOAD STATE pages: moving in the
 * grid of slots, choosing one, and what each says. pause_menu.c owns the cursor
 * and which of the two is open. */
#pragma once

#include "port/pause_menu_view.h"

/* Read the slots again; call when either page opens. */
void pc_slot_page_open(void);
/* The cursor `step` slots on, round the grid. */
int pc_slot_page_move(int cursor, int step);
/* Fire on a slot. Returns 1 when the menu should close, for the slot to be written
 * or read on the next frame; saving over a filled one takes a second press. */
int pc_slot_page_select(int cursor, int saving);
/* A row per slot: its label, and the line about it shown while it is selected. */
int pc_slot_page_rows(PcPauseRow *rows, int saving);
