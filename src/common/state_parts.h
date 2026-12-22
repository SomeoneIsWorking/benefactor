/* state_parts.h — native state that belongs to the game's own.
 *
 * A saved state is the guest's memory and CPU plus g_state (game_state.h) plus
 * the statics native owners keep between frames: a jump in flight, a banner on
 * screen, the objects captured for the wide view. Each owner names its own here,
 * once, when it registers. No part may hold a host pointer. */
#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Registering the same data again is a no-op. */
void state_part_add(const char *name, void *data, size_t size);
#define STATE_PART(variable) state_part_add(#variable, &(variable), sizeof(variable))
#define STATE_PAIR(first, second) /* a list and its length, and the like */                        \
    do {                                                                                           \
        STATE_PART(first);                                                                         \
        STATE_PART(second);                                                                        \
    } while (0)

size_t state_parts_size(void);
void state_parts_save(uint8_t *destination);
void state_parts_load(const uint8_t *source);
/* Changes when a part is added, removed or resized: an older save's no longer fit. */
uint32_t state_parts_layout(void);

#ifdef __cplusplus
} /* extern "C" */
#endif
