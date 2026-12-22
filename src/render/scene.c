/* scene.c — draw-list storage + the CPU rasterizer (the reference consumer).
 *
 * The CPU rasterizer reproduces the old software compositing exactly, which is
 * how Phase 1 proves the draw list is lossless: same pixels as before, just
 * routed through the seam. The SDL consumer draws the SAME list.
 * See instructions/gpu-renderer-plan.md. */
#include "render/scene.h"
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

void scene_reset(Scene *s) {
    static uint32_t s_serial;
    s->serial = ++s_serial;
    s->nquads = 0;
    s->arena_used = 0;
    s->shadow_next = 0;
    if (!s->arena) {
        s->arena = malloc(SCENE_ARENA_BYTES);
    }
}

void scene_set_pal_rows(Scene *s, const uint32_t *src, int nrows) {
    if (nrows > SCENE_MAX_ROWS) {
        nrows = SCENE_MAX_ROWS;
    }
    memcpy(s->pal_rows, src, (size_t)nrows * SCENE_PAL * sizeof(uint32_t));
}

uint8_t *scene_alloc_idx(Scene *s, uint32_t nbytes) {
    if (!s->arena) {
        return NULL;
    }
    /* keep allocations word-aligned (R8 texture rows upload fine either way, but
     * alignment avoids surprises if a consumer reinterprets the arena) */
    nbytes = (nbytes + 3u) & ~3u;
    if (s->arena_used + nbytes > SCENE_ARENA_BYTES) {
        return NULL;
    }
    uint8_t *p = s->arena + s->arena_used;
    s->arena_used += nbytes;
    return p;
}

static void scene_add_quad_space(Scene *s, int x, int y, int w, int h, const uint8_t *idx,
                                 int stride, uint8_t space) {
    if (s->nquads >= SCENE_MAX_QUADS || !idx) {
        return;
    }
    SceneQuad *q = &s->quads[s->nquads++];
    memset(q, 0, sizeof *q);
    q->x = q->ax = x;
    q->y = q->ay = y;
    q->draw_x = (float)x;
    q->draw_y = (float)y;
    q->w = w;
    q->h = h;
    q->idx = idx;
    q->stride = stride;
    q->space = space;
    /* Only world-space character sprites cast a shadow (never screen-fixed UI). */
    q->shadow = (space == SCENE_SPACE_WORLD) ? s->shadow_next : 0;
}

void scene_add_quad(Scene *s, int x, int y, int w, int h, const uint8_t *idx, int stride) {
    scene_add_quad_space(s, x, y, w, h, idx, stride, SCENE_SPACE_WORLD);
}

void scene_add_quad_screen(Scene *s, int x, int y, int w, int h, const uint8_t *idx, int stride) {
    scene_add_quad_space(s, x, y, w, h, idx, stride, SCENE_SPACE_SCREEN);
}

void scene_track(Scene *s, uint32_t key, int ax, int ay) {
    if (s->nquads > 0) {
        SceneQuad *q = &s->quads[s->nquads - 1];
        q->key = key;
        q->ax = ax;
        q->ay = ay;
    }
}

void scene_line_walk(int dx, int dy, void (*plot)(void *user, int x, int y), void *user) {
    const int w = abs(dx), h = -abs(dy);
    const int sx = dx > 0 ? 1 : -1, sy = dy > 0 ? 1 : -1;
    int err = w + h, x = 0, y = 0;
    for (;;) {
        plot(user, x, y);
        if (x == dx && y == dy) {
            return;
        }
        const int e2 = 2 * err;
        if (e2 >= h) {
            err += h;
            x += sx;
        }
        if (e2 <= w) {
            err += w;
            y += sy;
        }
    }
}

typedef struct {
    uint8_t *idx; /* the texel of the line's first end */
    int stride;
    uint8_t ci;
} LineBitmap;

static void line_bitmap_plot(void *user, int x, int y) {
    const LineBitmap *b = user;
    b->idx[(ptrdiff_t)y * b->stride + x] = b->ci;
}

void scene_add_line(Scene *s, uint32_t key, int x0, int y0, int x1, int y1, uint8_t ci) {
    const int left = x0 < x1 ? x0 : x1, top = y0 < y1 ? y0 : y1;
    const int w = abs(x1 - x0) + 1, h = abs(y1 - y0) + 1;
    uint8_t *idx = scene_alloc_idx(s, (uint32_t)w * (uint32_t)h);
    if (!idx || s->nquads >= SCENE_MAX_QUADS) {
        return;
    }
    memset(idx, SCENE_TRANSPARENT, (size_t)w * (size_t)h);
    LineBitmap b = {idx + (ptrdiff_t)(y0 - top) * w + (x0 - left), w, ci};
    scene_line_walk(x1 - x0, y1 - y0, line_bitmap_plot, &b);
    scene_add_quad(s, left, top, w, h, idx, w);
    scene_track(s, key, x0, y0);
    SceneQuad *q = &s->quads[s->nquads - 1];
    q->line = 1;
    q->line_ci = ci;
    q->bx = x1;
    q->by = y1;
}

void scene_composite_argb(const Scene *s, uint32_t *dst, int dst_w, int dst_h, int y_lo, int y_hi) {
    if (y_lo < 0) {
        y_lo = 0;
    }
    if (y_hi > dst_h) {
        y_hi = dst_h;
    }
    for (int i = 0; i < s->nquads; i++) {
        const SceneQuad *q = &s->quads[i];
        if (q->space != SCENE_SPACE_WORLD) {
            continue;
        }
        for (int r = 0; r < q->h; r++) {
            int dy = q->y + r;
            if (dy < y_lo || dy >= y_hi) {
                continue;
            }
            const uint8_t *row = q->idx + (size_t)r * q->stride;
            const uint32_t *pal = s->pal_rows[dy];
            uint32_t *out = dst + (size_t)dy * dst_w;
            for (int c = 0; c < q->w; c++) {
                uint8_t v = row[c];
                if (v == SCENE_TRANSPARENT) {
                    continue;
                }
                int dx = q->x + c;
                if (dx < 0 || dx >= dst_w) {
                    continue;
                }
                out[dx] = 0xFF000000u | (pal[v & (SCENE_PAL - 1)] & 0x00FFFFFFu);
            }
        }
    }
}

void scene_composite_screen_argb(const Scene *s, uint32_t *dst, int dst_w, int dst_h) {
    for (int i = 0; i < s->nquads; i++) {
        const SceneQuad *q = &s->quads[i];
        if (q->space != SCENE_SPACE_SCREEN) {
            continue;
        }
        for (int r = 0; r < q->h; r++) {
            int dy = q->y + r;
            if (dy < 0 || dy >= dst_h) {
                continue;
            }
            const uint8_t *row = q->idx + (size_t)r * q->stride;
            const uint32_t *pal = s->pal_rows[dy];
            uint32_t *out = dst + (size_t)dy * dst_w;
            for (int c = 0; c < q->w; c++) {
                uint8_t v = row[c];
                if (v == SCENE_TRANSPARENT) {
                    continue;
                }
                int dx = q->x + c;
                if (dx < 0 || dx >= dst_w) {
                    continue;
                }
                out[dx] = 0xFF000000u | (pal[v & (SCENE_PAL - 1)] & 0x00FFFFFFu);
            }
        }
    }
}
