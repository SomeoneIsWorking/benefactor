/* save_states.h — the player's save slots, the save and load keys, and rewind.
 *
 * Requests are carried out between frame steps, by pc_save_states_tick. A save
 * asked for where the game cannot be saved waits for the next frame where it can
 * (pc_savestate_allowed), which is a fraction of a second away at most. */
#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PC_STATE_SLOTS 9
#define PC_STATE_QUICK 0 /* the slot of the save and load keys */
#define PC_STATE_PICTURE_W 96
#define PC_STATE_PICTURE_H 56

typedef struct {
    int used;
    int loadable;   /* 0: saved by a version whose states do not fit this one */
    char title[64]; /* the level's name, or the screen's */
    char when[24];
    uint32_t picture[PC_STATE_PICTURE_W * PC_STATE_PICTURE_H]; /* ARGB, letterboxed */
} PcStateSlot;

const PcStateSlot *pc_state_slot(int slot);
/* Read every slot's file again, before showing them. */
void pc_state_slots_refresh(void);

void pc_state_request_save(int slot);
void pc_state_request_load(int slot);

/* Once per frame step, before the game runs. Returns 1 when the frame belongs to
 * the rewind instead: present it, and do not run the game. */
int pc_save_states_tick(void);
int pc_rewinding(void);
void pc_rewind_hold(int held); /* the control channel's rewind key */

/* The frame about to be shown, before any of our own drawing goes over it. */
void pc_save_states_picture(const uint32_t *argb, int width, int height);

#ifdef __cplusplus
} /* extern "C" */
#endif
