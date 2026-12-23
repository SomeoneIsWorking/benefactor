#include "port/update_page.h"

#include "port/config.h"
#include "port/update.h"

#include <stdio.h>

enum { ROW_ACTION = 0, ROW_AUTOMATIC, ROW_BACK };

/* What the first row does now. */
enum { ACTION_CHECK = 0, ACTION_WAIT, ACTION_INSTALL, ACTION_RESTART };

static int s_awaited = 0; /* the player pressed for the new version, and is still here */
static int s_restart = 0; /* or pressed RESTART */

static int action(void) {
    switch (pc_update_state()) {
    case PC_UPDATE_CHECKING:
    case PC_UPDATE_DOWNLOADING:
    case PC_UPDATE_PREPARING:
        return ACTION_WAIT;
    case PC_UPDATE_READY:
        return ACTION_RESTART;
    default:
        return pc_update_latest()[0] != '\0' && pc_update_by_hand()[0] == '\0' ? ACTION_INSTALL
                                                                               : ACTION_CHECK;
    }
}

static int allowed(int what, int may_restart) {
    return what == ACTION_CHECK || (what != ACTION_WAIT && may_restart);
}

static void name_action(PcPauseRow *row, int what) {
    const char *version = pc_update_latest();
    switch (what) {
    case ACTION_WAIT:
        snprintf(row->label, sizeof row->label, "PLEASE WAIT");
        break;
    case ACTION_INSTALL:
        snprintf(row->label, sizeof row->label, "%s %s",
                 pc_update_state() == PC_UPDATE_FAILED ? "TRY AGAIN:" : "UPDATE TO", version);
        break;
    case ACTION_RESTART:
        snprintf(row->label, sizeof row->label, "RESTART INTO %s", version);
        break;
    default:
        snprintf(row->label, sizeof row->label, "CHECK NOW");
        break;
    }
}

int pc_update_page_rows(PcPauseRow *rows, int may_restart, char *text, size_t capacity) {
    const int what = action();
    name_action(&rows[ROW_ACTION], what);
    rows[ROW_ACTION].disabled = !allowed(what, may_restart);
    if (what != ACTION_WAIT && rows[ROW_ACTION].disabled) {
        snprintf(rows[ROW_ACTION].value, sizeof rows[ROW_ACTION].value, "NOT DURING A LEVEL");
        rows[ROW_ACTION].has_value = 1;
    }
    snprintf(rows[ROW_AUTOMATIC].label, sizeof rows[ROW_AUTOMATIC].label, "AUTOMATIC CHECK");
    snprintf(rows[ROW_AUTOMATIC].value, sizeof rows[ROW_AUTOMATIC].value, "%s",
             pc_cfg_bool("update_check", 1) ? "ON" : "OFF");
    rows[ROW_AUTOMATIC].has_value = 1;
    snprintf(rows[ROW_BACK].label, sizeof rows[ROW_BACK].label, "BACK");

    const char *notes = pc_update_notes();
    const char *by_hand = pc_update_by_hand();
    if (by_hand[0] == '\0') {
        snprintf(text, capacity, "%s", notes);
    } else {
        snprintf(text, capacity, "%s%sTHE GAME CANNOT UPDATE ITSELF HERE: %s.", notes,
                 notes[0] != '\0' ? "\n" : "", by_hand);
    }
    return PC_UPDATE_PAGE_ROWS;
}

int pc_update_page_select(int row, int may_restart) {
    const int what = action();
    if (row != ROW_ACTION) {
        pc_update_page_cycle(row);
        return row == ROW_BACK;
    }
    if (!allowed(what, may_restart)) {
        return 0;
    }
    switch (what) {
    case ACTION_INSTALL:
        pc_update_install();
        s_awaited = 1;
        break;
    case ACTION_RESTART:
        s_restart = 1;
        break;
    default:
        pc_update_check_now();
        break;
    }
    return 0;
}

void pc_update_page_cycle(int row) {
    if (row == ROW_AUTOMATIC) {
        pc_cfg_persist("update_check", pc_cfg_bool("update_check", 1) ? "false" : "true");
    }
}

int pc_update_page_restarts(void) {
    if (!(s_awaited || s_restart) || pc_update_state() != PC_UPDATE_READY) {
        return 0;
    }
    s_awaited = 0;
    s_restart = 0;
    return pc_update_restart();
}

void pc_update_page_left(void) {
    s_awaited = 0;
}
