#include "render/scene_motion.h"
#include <stdlib.h>
#include <string.h>

/* No declared cut covers a teleport inside a level. Nothing the engine moves
 * travels this far in one tick, so a longer step is drawn where it lands. */
#define JUMP_LIMIT 32
/* The same for the camera, which can also be sent to a new place. */
#define VIEW_JUMP_LIMIT 64
#define SLOTS 4096 /* a power of two, comfortably above the moving quads */

typedef struct {
    int x0, y0, x1, y1; /* the record's position; for a line, both ends */
} Place;

typedef struct {
    uint32_t key; /* 0 = empty */
    int twice;    /* two quads claimed the key: neither is matched */
    Place at;
} Slot;

static Slot s_last[SLOTS];
static int s_last_valid, s_last_view;
static Place s_from[SCENE_MAX_QUADS]; /* per quad of the current tick */
static int s_from_view;
static int s_keyed, s_matched;

static Slot *slot_for(uint32_t key) {
    uint32_t i = (key * 2654435761u) & (SLOTS - 1);
    for (int probes = 0; probes < SLOTS; probes++) {
        if (s_last[i].key == key || s_last[i].key == 0) {
            return &s_last[i];
        }
        i = (i + 1) & (SLOTS - 1);
    }
    return NULL;
}

static Place place_of(const SceneQuad *q) {
    return (Place){q->ax, q->ay, q->bx, q->by};
}

void scene_motion_remember(const Scene *s) {
    memset(s_last, 0, sizeof s_last);
    for (int i = 0; i < s->nquads; i++) {
        const SceneQuad *q = &s->quads[i];
        Slot *slot = q->key ? slot_for(q->key) : NULL;
        if (!slot) {
            continue;
        }
        slot->twice = slot->key == q->key;
        slot->key = q->key;
        slot->at = place_of(q);
    }
    s_last_view = s->view_left;
    s_last_valid = 1;
}

void scene_motion_cut(void) {
    s_last_valid = 0;
}

static int near(int a, int b, int limit) {
    return abs(a - b) <= limit;
}

static int follows(const Place *from, const Place *to) {
    return near(from->x0, to->x0, JUMP_LIMIT) && near(from->y0, to->y0, JUMP_LIMIT) &&
           near(from->x1, to->x1, JUMP_LIMIT) && near(from->y1, to->y1, JUMP_LIMIT);
}

void scene_motion_pair(const Scene *s) {
    const int joined = s_last_valid && near(s_last_view, s->view_left, VIEW_JUMP_LIMIT);
    s_keyed = s_matched = 0;
    s_from_view = joined ? s_last_view : s->view_left;
    for (int i = 0; i < s->nquads; i++) {
        const SceneQuad *q = &s->quads[i];
        s_from[i] = place_of(q);
        s_keyed += q->key != 0;
        const Slot *slot = joined && q->key ? slot_for(q->key) : NULL;
        if (slot && slot->key == q->key && !slot->twice && follows(&slot->at, &s_from[i])) {
            s_from[i] = slot->at;
            s_matched++;
        }
    }
}

void scene_motion_pose(Scene *s, double t) {
    const float back = (float)(1.0 - (t < 0.0 ? 0.0 : t > 1.0 ? 1.0 : t));
    s->draw_view = (float)s->view_left + (float)(s_from_view - s->view_left) * back;
    for (int i = 0; i < s->nquads; i++) {
        SceneQuad *q = &s->quads[i];
        const Place *from = &s_from[i];
        /* The record moves; its artwork's own offset from the record does not. */
        q->draw_x = (float)q->x + (float)(from->x0 - q->ax) * back;
        q->draw_y = (float)q->y + (float)(from->y0 - q->ay) * back;
        if (q->line) {
            q->draw_x = (float)q->ax + (float)(from->x0 - q->ax) * back;
            q->draw_y = (float)q->ay + (float)(from->y0 - q->ay) * back;
            q->draw_dx = (float)q->bx + (float)(from->x1 - q->bx) * back - q->draw_x;
            q->draw_dy = (float)q->by + (float)(from->y1 - q->by) * back - q->draw_y;
        }
    }
}

void scene_motion_counts(int *keyed, int *matched) {
    *keyed = s_keyed;
    *matched = s_matched;
}
