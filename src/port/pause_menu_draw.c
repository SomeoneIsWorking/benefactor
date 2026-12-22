/* src/port/pause_menu_draw.c — the pause menu's pixels.
 *
 * Every page is the same picture: the frame dimmed by half, a bordered panel
 * centred on it, and one row per line inside it. What the rows SAY is decided
 * in src/port/pause_menu.c and handed over as a PcPauseView snapshot (see
 * pause_menu_view.h); this file turns that into fills and glyphs and knows
 * nothing else about the menu. The save and load pages are a grid instead, with
 * the picture of each slot (port/save_states.h).
 *
 * Called from hw_present_frame (src/engine/hw.c) after native_render_frame has
 * composed the game's frame, the same hook point as pc_level_select_overlay.
 */

#include "common/version.h"
#include "port/config.h"
#include "port/overlay_ui.h"
#include "port/pause_menu_view.h"
#include "port/save_states.h"
#include "port/update_check.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>

extern void pc_fill_rect(uint32_t *fb, int x0, int y0, int w, int h, uint32_t argb);
extern int pc_draw_text(uint32_t *fb, int x, int y, const char *s, int scale, uint32_t argb);

/* Text width in pixels: the overlay font is a fixed 6px cell. */
static int text_width(const char *text) {
    return (int)strlen(text) * 6;
}

static void draw_panel(uint32_t *fb, int px, int py, int pw, int ph, const char *title) {
    pc_fill_rect(fb, px, py, pw, ph, 0xFF101830);
    pc_fill_rect(fb, px, py, pw, 1, 0xFFFFD040);
    pc_fill_rect(fb, px, py + ph - 1, pw, 1, 0xFFFFD040);
    pc_fill_rect(fb, px, py, 1, ph, 0xFFFFD040);
    pc_fill_rect(fb, px + pw - 1, py, 1, ph, 0xFFFFD040);
    pc_draw_text(fb, px + 8, py + 6, title, 1, 0xFFFFE070);
    /* Which build this is, where a player reporting a problem will see it. */
    char version[32];
    snprintf(version, sizeof version, "v%s", pc_version());
    pc_draw_text(fb, px + pw - 8 - text_width(version), py + 6, version, 1, 0xFF90A0D0);
}

static void draw_row(uint32_t *fb, int px, int y, int selected, const char *label,
                     const char *value) {
    uint32_t colour = selected ? 0xFFFFFFFF : 0xFFB0B0C0;
    if (selected) {
        pc_draw_text(fb, px + 6, y, ">", 1, 0xFFFFE070);
    }
    pc_draw_text(fb, px + 16, y, label, 1, colour);
    if (value) {
        pc_draw_text(fb, px + 150, y, value, 1, selected ? 0xFFFFE070 : 0xFF90A0D0);
    }
}

/* Like draw_row but rendered dimmed — for rows that are inert in the current
 * context (e.g. GPU effects when the HARDWARE renderer is off). */
static void draw_row_disabled(uint32_t *fb, int px, int y, int selected, const char *label,
                              const char *value) {
    if (selected) {
        pc_draw_text(fb, px + 6, y, ">", 1, 0xFF707058);
    }
    pc_draw_text(fb, px + 16, y, label, 1, 0xFF606070);
    if (value) {
        pc_draw_text(fb, px + 150, y, value, 1, 0xFF505060);
    }
}

/* Right-pointing triangle at the right edge of a row — marks a row that OPENS A
 * SUBMENU (vs one that cycles a value in place). Drawn right-aligned inside the
 * panel; `pw` is the panel width, `y` the row's text baseline. 7px tall to match
 * the glyph height; the left edge is vertical and it narrows to a tip on the
 * right (the "there's more this way" affordance). */
static void draw_submenu_arrow(uint32_t *fb, int px, int pw, int y, int selected) {
    uint32_t argb = selected ? 0xFFFFE070 : 0xFF90A0D0;
    int rx = px + pw - 12;
    for (int r = 0; r < 7; r++) {
        int wdt = (r <= 3) ? (r + 1) : (7 - r);
        pc_fill_rect(fb, rx, y + r, wdt, 1, argb);
    }
}

/* The update check's state under the panel. A check that could not run says
 * so: "up to date" is a claim this port only makes when it has an answer, and
 * the player can turn the check off, in which case there is nothing at all. A
 * failure's reason can be longer than the screen is wide, so it wraps at a word
 * onto a second line rather than losing its end. */
enum { kStatusLines = 2, kStatusLineHeight = 11 };

/* Splits `text` into at most kStatusLines lines of `width` characters, breaking
 * at spaces; a last line that still does not fit ends in "...". */
static int wrap_status(const char *text, int width, char lines[kStatusLines][96]) {
    int count = 0;
    while (*text != '\0' && count < kStatusLines) {
        int length = (int)strlen(text);
        int take = length;
        if (take > width) {
            take = width;
            if (count < kStatusLines - 1) {
                while (take > 0 && text[take] != ' ') {
                    take--;
                }
                if (take == 0) {
                    take = width;
                }
            }
        }
        if (take > 95) {
            take = 95;
        }
        memcpy(lines[count], text, (size_t)take);
        lines[count][take] = '\0';
        if (count == kStatusLines - 1 && take < length && take >= 3) {
            memcpy(lines[count] + take - 3, "...", 3);
        }
        text += take;
        while (*text == ' ') {
            text++;
        }
        count++;
    }
    return count;
}

static void draw_update_status(uint32_t *fb) {
    if (!pc_cfg_bool("update_check", 1)) {
        return;
    }
    const char *line = pc_update_line();
    if (line == NULL || line[0] == '\0') {
        return;
    }
    const int ow = pc_overlay_w(), oh = pc_overlay_h();
    char lines[kStatusLines][96];
    const int count = wrap_status(line, (ow - 16) / 6, lines);
    int widest = 0;
    for (int i = 0; i < count; i++) {
        const int width = text_width(lines[i]);
        widest = width > widest ? width : widest;
    }
    const int x = (ow - widest) / 2;
    const int top = oh - 22 - (count - 1) * kStatusLineHeight;
    const int height = 15 + (count - 1) * kStatusLineHeight;
    pc_fill_rect(fb, x - 6, top - 4, widest + 12, height, 0xFF101830);
    pc_fill_rect(fb, x - 6, top - 4, widest + 12, 1, 0xFF35516A);
    pc_fill_rect(fb, x - 6, top - 4 + height - 1, widest + 12, 1, 0xFF35516A);
    const PcUpdateState state = pc_update_state();
    uint32_t colour = 0xFF90A0D0;
    if (state == PC_UPDATE_AVAILABLE) {
        colour = 0xFFFFD040;
    } else if (state == PC_UPDATE_FAILED) {
        colour = 0xFFE08080;
    } else if (state == PC_UPDATE_CURRENT) {
        colour = 0xFF80D090;
    }
    for (int i = 0; i < count; i++) {
        pc_draw_text(fb, (ow - text_width(lines[i])) / 2, top + i * kStatusLineHeight, lines[i], 1,
                     colour);
    }
}

/* Panel width per page. Each is sized for the widest thing its page draws, so
 * the number belongs with the drawing and not with the row model:
 *   MAIN     — the longest label, "EXIT TO MAIN MENU" (17ch)
 *   OPTIONS  — the value column at x+150 must fit "WIDESCREEN 16:9" (15ch)
 *   BIND_*   — room for multi-chord defaults ("Z, LCtrl, Space, Return") */
static int panel_width(int page) {
    switch (page) {
    case PG_MAIN:
        return 160;
    case PG_OPTIONS:
        return 264;
    case PG_GRAPHICS:
        return 240;
    case PG_CONTROLS:
        return 264;
    case PG_EXTRA:
    case PG_CHEATS:
        return 230;
    default:
        return 300;
    }
}

/* Dim the background by overlaying ~50%-black across the whole frame. Use the live
 * overlay target size (the wide output), so the dim spans the full widescreen view. */
static void dim_background(uint32_t *fb) {
    const int ow = pc_overlay_w(), oh = pc_overlay_h();
    for (int i = 0; i < ow * oh; i++) {
        uint32_t p = fb[i];
        uint32_t r = (p >> 16) & 0xFF, g = (p >> 8) & 0xFF, b = p & 0xFF;
        r >>= 1;
        g >>= 1;
        b >>= 1;
        fb[i] = 0xFF000000 | (r << 16) | (g << 8) | b;
    }
}

static void draw_pause_page(uint32_t *fb, const PcPauseView *view) {
    dim_background(fb);

    const int row_h = 11;
    const int ow = pc_overlay_w(), oh = pc_overlay_h();
    const int pw = panel_width(view->page);
    const int ph = 22 + view->row_count * row_h + 8;
    const int px = (ow - pw) / 2, py = (oh - ph) / 2;
    draw_panel(fb, px, py, pw, ph, view->title);

    for (int i = 0; i < view->row_count; i++) {
        const PcPauseRow *row = &view->rows[i];
        const char *value = row->has_value ? row->value : NULL;
        const int selected = (i == view->cursor);
        const int y = py + 22 + i * row_h;
        if (row->disabled) {
            draw_row_disabled(fb, px, y, selected, row->label, value);
        } else {
            draw_row(fb, px, y, selected, row->label, value);
        }
        if (row->submenu) {
            draw_submenu_arrow(fb, px, pw, y, selected);
        }
    }
}

static void draw_picture(uint32_t *fb, int x, int y, const PcStateSlot *slot, int dimmed) {
    const int ow = pc_overlay_w(), oh = pc_overlay_h();
    for (int row = 0; row < PC_STATE_PICTURE_H; row++) {
        for (int column = 0; column < PC_STATE_PICTURE_W; column++) {
            const int to_x = x + column, to_y = y + row;
            if (to_x < 0 || to_y < 0 || to_x >= ow || to_y >= oh) {
                continue;
            }
            const uint32_t pixel = slot->picture[row * PC_STATE_PICTURE_W + column];
            fb[to_y * ow + to_x] = dimmed ? 0xFF000000 | ((pixel >> 2) & 0x3F3F3F) : pixel;
        }
    }
}

static void draw_slot_page(uint32_t *fb, const PcPauseView *view) {
    enum { kGap = 8, kLabel = 14, kTop = 20, kFooter = 18 };
    const int cell_w = PC_STATE_PICTURE_W + kGap, cell_h = PC_STATE_PICTURE_H + kLabel;
    const int rows = (view->row_count + PC_PAUSE_GRID_COLUMNS - 1) / PC_PAUSE_GRID_COLUMNS;
    const int pw = PC_PAUSE_GRID_COLUMNS * cell_w + kGap;
    const int ph = kTop + rows * cell_h + kFooter;
    const int px = (pc_overlay_w() - pw) / 2, py = (pc_overlay_h() - ph) / 2;
    dim_background(fb);
    draw_panel(fb, px, py, pw, ph, view->title);
    for (int i = 0; i < view->row_count; i++) {
        const PcPauseRow *row = &view->rows[i];
        const PcStateSlot *slot = pc_state_slot(i);
        const int selected = i == view->cursor;
        const int x = px + kGap + (i % PC_PAUSE_GRID_COLUMNS) * cell_w;
        const int y = py + kTop + (i / PC_PAUSE_GRID_COLUMNS) * cell_h;
        pc_fill_rect(fb, x - 2, y - 2, PC_STATE_PICTURE_W + 4, PC_STATE_PICTURE_H + 4,
                     selected ? 0xFFFFD040 : 0xFF35516A);
        if (slot->used) {
            draw_picture(fb, x, y, slot, row->disabled);
        } else {
            pc_fill_rect(fb, x, y, PC_STATE_PICTURE_W, PC_STATE_PICTURE_H, 0xFF080C18);
            pc_draw_text(fb, x + (PC_STATE_PICTURE_W - text_width("EMPTY")) / 2,
                         y + PC_STATE_PICTURE_H / 2 - 3, "EMPTY", 1, 0xFF606070);
        }
        pc_draw_text(fb, x, y + PC_STATE_PICTURE_H + 4, row->label, 1,
                     selected ? 0xFFFFFFFF : 0xFFB0B0C0);
    }
    pc_draw_text(fb, px + kGap, py + ph - 12, view->rows[view->cursor].value, 1, 0xFFFFE070);
}

/* The page's own drawing, then the one line that is not part of any page. */
void pc_pause_menu_overlay(uint32_t *fb) {
    PcPauseView view;
    if (!pc_pause_view_build(&view)) {
        return;
    }
    if (view.page == PG_SAVE || view.page == PG_LOAD) {
        draw_slot_page(fb, &view); /* fills the screen, the update line's place too */
        return;
    }
    draw_pause_page(fb, &view);
    draw_update_status(fb);
}
