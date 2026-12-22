#include "port/slot_page.h"

#include "port/save_states.h"
#include <stdio.h>

/* The filled slot the player pressed once to save over, or -1. */
static int s_replace_slot = -1;

void pc_slot_page_open(void) {
    pc_state_slots_refresh();
    s_replace_slot = -1;
}

int pc_slot_page_move(int cursor, int step) {
    s_replace_slot = -1;
    return (cursor + step + PC_STATE_SLOTS) % PC_STATE_SLOTS;
}

int pc_slot_page_select(int cursor, int saving) {
    const PcStateSlot *slot = pc_state_slot(cursor);
    if (!saving) {
        if (!slot->loadable) {
            return 0;
        }
        pc_state_request_load(cursor);
        return 1;
    }
    if (slot->used && s_replace_slot != cursor) {
        s_replace_slot = cursor;
        return 0;
    }
    pc_state_request_save(cursor);
    return 1;
}

int pc_slot_page_rows(PcPauseRow *rows, int saving) {
    for (int i = 0; i < PC_STATE_SLOTS; i++) {
        const PcStateSlot *slot = pc_state_slot(i);
        PcPauseRow *row = &rows[i];
        if (i == PC_STATE_QUICK) {
            snprintf(row->label, sizeof row->label, "QUICK");
        } else {
            snprintf(row->label, sizeof row->label, "SLOT %d", i);
        }
        if (s_replace_slot == i) {
            snprintf(row->value, sizeof row->value, "PRESS AGAIN TO REPLACE");
        } else if (!slot->used) {
            snprintf(row->value, sizeof row->value, "EMPTY");
        } else if (!saving && !slot->loadable) {
            snprintf(row->value, sizeof row->value, "SAVED BY ANOTHER VERSION");
        } else {
            snprintf(row->value, sizeof row->value, "%.36s  %s", slot->title, slot->when);
        }
        row->has_value = 1;
        row->disabled = !saving && !slot->loadable;
    }
    return PC_STATE_SLOTS;
}
