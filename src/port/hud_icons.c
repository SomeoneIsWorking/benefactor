/* pc_hud_icons.c — small vector-drawn HUD status icons, top-left corner.
 *
 * Drawn into the composed output surface (same overlay stage as the pause
 * menu / toast in hw_present_frame), so they ride on top of everything and
 * work at any output width. Each icon is rasterised from simple shapes
 * (triangles / rects / circles) at 2x with a 1px dark outline — crisp at the
 * native pixel scale, no asset files.
 *
 *   FAST-FORWARD (two right-pointing triangles + bar)  — while the PI_FFWD
 *     binding is held (hw_ffwd_active).
 *   REWIND (the same, mirrored)                        — while rewinding.
 *   CAMERA (body + lens + viewfinder bump)             — while the free cam
 *     is active (pc_freecam_active).
 */
#include "engine/hw.h" /* g_hw_perf / g_hw_perf_overlay (F3 profiler) */
#include "port/save_states.h"
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

extern int pc_overlay_w(void), pc_overlay_h(void);
extern int hw_ffwd_active(void);
extern int pc_freecam_active(void);
extern int pc_draw_text(uint32_t *fb, int x, int y, const char *s, int scale, uint32_t argb);
extern void hw_overlay_rect(int x, int y, int w, int h); /* scene-present re-assert */

#define ICON_W 22
#define ICON_H 16
#define ICON_X 8
#define ICON_Y 8
#define ICON_GAP 6

#define COL_FILL 0xFFFFFFFFu
#define COL_OUTLINE 0xFF202020u

/* 1 when the icon overlay has anything to draw. These are LIGHT overlays: they
 * do NOT force the blit present path — each drawn element registers a
 * hw_overlay_rect() and the per-sprite scene present re-asserts those regions
 * on top, so fast-forward / free cam keep the Hardware renderer running. */
int pc_hud_icons_active(void) {
    return pc_rewinding() || hw_ffwd_active() || pc_freecam_active() || g_hw_perf_overlay;
}

/* ── Shape coverage tests (icon-local px) ──────────────────────────────────── */

/* Fast-forward: two right triangles (4..) + a vertical bar at the right. */
static int ff_shape(int x, int y) {
    int mid = ICON_H / 2;
    int dy = y < mid ? mid - y : y - mid; /* distance from the mid row */
    /* triangle 0 spans x 0..7, triangle 1 spans x 8..15; each is widest at its
     * left edge and converges to the apex at its right edge (right-pointing). */
    for (int t = 0; t < 2; t++) {
        int lx = x - t * 8;
        if (lx >= 0 && lx < 8 && dy <= 7 - lx) {
            return 1;
        }
    }
    if (x >= 18 && x <= 19 && y >= 1 && y < ICON_H - 1) {
        return 1; /* end bar */
    }
    return 0;
}

static int rewind_shape(int x, int y) {
    return ff_shape(ICON_W - 1 - x, y);
}

/* Camera: viewfinder bump on top, rounded body, lens ring. */
static int cam_shape(int x, int y) {
    /* bump: x 7..14, y 0..2 */
    if (y >= 0 && y <= 2 && x >= 7 && x <= 14) {
        return 1;
    }
    /* body: x 0..21, y 3..15 */
    if (y >= 3 && y <= 15 && x >= 0 && x <= 21) {
        /* lens hole: ring around (11, 9), inner r2 dark hole handled by caller
         * via outline colour — here body minus inner circle */
        int dx = x - 11, dy = y - 9;
        int r2 = dx * dx + dy * dy;
        if (r2 <= 6) {
            return 0; /* lens hole (drawn as outline colour) */
        }
        return 1;
    }
    return 0;
}

static int cam_hole(int x, int y) {
    int dx = x - 11, dy = y - 9;
    return (y >= 3 && y <= 15 && x >= 0 && x <= 21 && dx * dx + dy * dy <= 6);
}

/* Draw one icon: outline = the shape dilated by 1px in dark, then the fill. */
static void draw_icon(uint32_t *fb, int ow, int oh, int ox, int oy, int (*shape)(int, int),
                      int (*hole)(int, int)) {
    for (int y = -1; y <= ICON_H; y++) {
        int py = oy + y;
        if (py < 0 || py >= oh) {
            continue;
        }
        for (int x = -1; x <= ICON_W; x++) {
            int px = ox + x;
            if (px < 0 || px >= ow) {
                continue;
            }
            if (shape(x, y)) {
                fb[(size_t)py * ow + px] = COL_FILL;
                continue;
            }
            if (hole && hole(x, y)) {
                fb[(size_t)py * ow + px] = COL_OUTLINE;
                continue;
            }
            /* outline: any 8-neighbour inside the shape */
            int near = 0;
            for (int j = -1; j <= 1 && !near; j++) {
                for (int i = -1; i <= 1 && !near; i++) {
                    if (shape(x + i, y + j)) {
                        near = 1;
                    }
                }
            }
            if (near) {
                fb[(size_t)py * ow + px] = COL_OUTLINE;
            }
        }
    }
}

void pc_hud_icons_overlay(uint32_t *fb) {
    if (!pc_hud_icons_active()) {
        return;
    }
    int ow = pc_overlay_w(), oh = pc_overlay_h();
    int x = ICON_X;
    if (pc_rewinding()) {
        draw_icon(fb, ow, oh, x, ICON_Y, rewind_shape, 0);
        hw_overlay_rect(x - 1, ICON_Y - 1, ICON_W + 2, ICON_H + 2);
        x += ICON_W + ICON_GAP;
    }
    if (hw_ffwd_active()) {
        draw_icon(fb, ow, oh, x, ICON_Y, ff_shape, 0);
        hw_overlay_rect(x - 1, ICON_Y - 1, ICON_W + 2, ICON_H + 2); /* incl. outline */
        x += ICON_W + ICON_GAP;
    }
    if (pc_freecam_active()) {
        draw_icon(fb, ow, oh, x, ICON_Y, cam_shape, cam_hole);
        hw_overlay_rect(x - 1, ICON_Y - 1, ICON_W + 2, ICON_H + 2);
    }

    /* F3 frame-time profiler, top-right: fps + per-section milliseconds.
     * "game" = the engine step minus the measured render/compose/present
     * (pc_step_threaded brackets the whole frame incl. presentation). */
    if (g_hw_perf_overlay) {
        const HwPerf *p = &g_hw_perf;
        uint32_t rcp = p->render_us + p->compose_us + p->present_us;
        uint32_t game = p->game_us > rcp ? p->game_us - rcp : 0;
        char line[96];
        snprintf(line, sizeof line,
                 "FPS %d  GAME %u.%u  RENDER %u.%u  COMPOSE %u.%u  PRESENT %u.%u MS", p->fps,
                 game / 1000, game % 1000 / 100, p->render_us / 1000, p->render_us % 1000 / 100,
                 p->compose_us / 1000, p->compose_us % 1000 / 100, p->present_us / 1000,
                 p->present_us % 1000 / 100);
        int len = 0;
        while (line[len]) {
            len++;
        }
        int x0 = ow - len * 6 - 6; /* right-align: 5px glyphs + 1px gap */
        if (x0 < 2) {
            x0 = 2;
        }
        pc_draw_text(fb, x0 + 1, 3, line, 1, 0xFF000000); /* drop shadow */
        pc_draw_text(fb, x0, 2, line, 1, 0xFF80FF80);
        hw_overlay_rect(x0, 2, len * 6 + 2, 9); /* text + 1px shadow offset */
    }
}
