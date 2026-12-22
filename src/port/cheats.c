/* cheats.c — see cheats.h. */
#include "port/cheats.h"

#include "common/game_state.h"
#include "port/config.h"
#include "port/port.h"

#include <stdio.h>
#include <string.h>
#include <strings.h>

#define LEVEL_KIND 0x1Fu        /* $1E.w low byte; 8 = the title's demo */
#define LEVEL_FLAGS 0x57FEBEu   /* $10AC(a5): bit 5 of this byte = won, bit 7 = over */
#define LEVEL_RUNNING 0x57FEA5u /* $1093(a5): bit 7 = the level's own loop has started */

enum { ROW_SKIP = 0, ROW_INVINCIBLE, ROW_FALL_DAMAGE, ROW_UNLOCK_ALL, ROW_BACK, NUM_ROWS };

static const char *const k_fall_values[] = {"vanilla", "light", "none"};
static const char *const k_fall_labels[] = {"ORIGINAL", "LIGHT", "NONE"};
enum { NUM_FALL = 3 };

int pc_cheat_fall_damage(void) {
    char value[16];
    if (pc_cfg_show("fall_damage", value, sizeof value, NULL)) {
        for (int i = 1; i < NUM_FALL; i++) {
            if (!strcasecmp(value, k_fall_values[i])) {
                return i;
            }
        }
    }
    return PC_FALL_DAMAGE_ORIGINAL;
}

int pc_cheat_invincible(void) {
    return pc_cfg_bool("invincible", 0);
}

int pc_level_skip_ready(void) {
    return g_gameplay_active && g_mem && g_mem[LEVEL_KIND] != 8 &&
           (g_mem[LEVEL_RUNNING] & 0x80) != 0 && (g_mem[LEVEL_FLAGS] & 0xA0) == 0;
}

void pc_level_skip(void) {
    if (pc_level_skip_ready()) {
        pc_complete_level();
    }
}

static void toggle(const char *key) {
    pc_cfg_persist(key, pc_cfg_bool(key, 0) ? "false" : "true");
}

static void row_text(PcPauseRow *row, const char *label, const char *value) {
    snprintf(row->label, sizeof row->label, "%s", label);
    if (value != NULL) {
        snprintf(row->value, sizeof row->value, "%s", value);
        row->has_value = 1;
    }
}

int pc_cheats_page_count(void) {
    return NUM_ROWS;
}

int pc_cheats_page_rows(PcPauseRow *rows) {
    const int invincible = pc_cheat_invincible();
    row_text(&rows[ROW_SKIP], "SKIP LEVEL", NULL);
    rows[ROW_SKIP].disabled = !pc_level_skip_ready();
    row_text(&rows[ROW_INVINCIBLE], "INVINCIBLE", invincible ? "ON" : "OFF");
    /* Falls take energy too, so being invincible decides them. */
    row_text(&rows[ROW_FALL_DAMAGE], "FALL DAMAGE",
             k_fall_labels[invincible ? PC_FALL_DAMAGE_NONE : pc_cheat_fall_damage()]);
    rows[ROW_FALL_DAMAGE].disabled = invincible;
    row_text(&rows[ROW_UNLOCK_ALL], "UNLOCK ALL LEVELS",
             pc_cfg_bool("unlock_all_levels", 0) ? "ON" : "OFF");
    row_text(&rows[ROW_BACK], "BACK", NULL);
    return NUM_ROWS;
}

int pc_cheats_page_select(int row, int dir) {
    switch (row) {
    case ROW_SKIP:
        return dir == 0 && pc_level_skip_ready() ? PC_CHEATS_SKIP_LEVEL : PC_CHEATS_STAY;
    case ROW_INVINCIBLE:
        toggle("invincible");
        break;
    case ROW_FALL_DAMAGE:
        if (!pc_cheat_invincible()) {
            char json[16];
            const int next = (pc_cheat_fall_damage() + (dir < 0 ? NUM_FALL - 1 : 1)) % NUM_FALL;
            snprintf(json, sizeof json, "\"%s\"", k_fall_values[next]);
            pc_cfg_persist("fall_damage", json);
        }
        break;
    case ROW_UNLOCK_ALL:
        toggle("unlock_all_levels");
        break;
    case ROW_BACK:
        return dir == 0 ? PC_CHEATS_BACK : PC_CHEATS_STAY;
    default:
        break;
    }
    return PC_CHEATS_STAY;
}
