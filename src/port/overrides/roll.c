/* roll.c — the ROLL button.
 *
 * On the original stick a roll is left/right and down together. This button asks
 * for the same move by itself: it writes that command into the word the player's
 * state machine reads, right after the game has decoded the stick, so the game's
 * own rules still decide (turn round first, stand up first, no rolling with a
 * Merry Man on the shoulders). $579A00 is the roll itself. */
#include "engine/hw.h"
#include "port/input.h"
#include "port/overlay_ui.h"
#include "port/port_internal.h"

#define ROLL_STATE 0x00579A00u

/* Fields of the player's block (a5). */
#define PLAYER_STATE 0xF70u   /* the move that owns the player, 0 = none     */
#define PLAYER_COMMAND 0xF80u /* decoded stick                              */
#define PLAYER_LOCKED 0x1093u /* bit 0: the game takes no input              */
#define PLAYER_FLAGS 0x10ACu  /* bit 1: faces right, bit 14: carries a man   */
#define PLAYER_POSE 0x10B0u   /* 0 stands, 4 / 12 walk right / left, 8 lies  */
#define POSE_LAST_ON_FOOT 12u /* above: ladders and the like                 */
#define GAME_MODE 0x1Eu       /* 8 = the attract demo plays recorded input   */
#define COMMAND_DOWN 0x02u
#define COMMAND_RIGHT 0x04u
#define COMMAND_LEFT 0x10u

/* A tap outlives the finger until the roll begins, for long enough to turn round
 * or land first; half a second later it is forgotten. Player input, like a held
 * key, so a saved state does not hold it. */
#define TAP_FRAMES 25
static int s_tap;
static int s_was_held;

void native_player_command(M68KCtx *ctx) {
    native_gameplay_input(ctx);

    const uint32_t player = ctx->A[5];
    const int held = pc_input_active(PI_ROLL) && !pc_freecam_active();
    if (held && !s_was_held) {
        s_tap = TAP_FRAMES;
    } else if (s_tap > 0) {
        s_tap--;
    }
    s_was_held = held;
    if (MR32(player + PLAYER_STATE) == ROLL_STATE) {
        s_tap = 0;
    }
    const uint32_t flags = MR16(player + PLAYER_FLAGS);
    if ((!held && !s_tap) || MR16(GAME_MODE) == 8 || (MR8(player + PLAYER_LOCKED) & 1u) ||
        (flags & 0x4000u) || MR16(player + PLAYER_POSE) > POSE_LAST_ON_FOOT) {
        return;
    }
    uint32_t side = MR16(player + PLAYER_COMMAND) & (COMMAND_LEFT | COMMAND_RIGHT);
    if (!side) {
        side = (flags & 2u) ? COMMAND_RIGHT : COMMAND_LEFT;
    }
    const uint32_t command = side | COMMAND_DOWN;
    MW16(player + PLAYER_COMMAND, (uint16_t)command);
    /* The decoder returns the command in d7 too, and the move table is picked by it. */
    ctx->D[7] = (ctx->D[7] & 0xFFFF0000u) | command;
}
