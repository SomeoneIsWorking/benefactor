/* level_complete.c — fire skips the LEVEL COMPLETE banner.
 *
 * The retail banner cannot be hurried. $577212 draws it and then runs two
 * loops, one pass per frame: $57725A until the jingle's last pattern, and
 * $5772CA until the remaining time ($1C.w) has been counted into the score.
 * Neither reads the fire button. Only the poll at $5772D6 after both of them
 * does, so a press during the first eight seconds is lost and the player has to
 * press again. The GAME OVER banner's loop ($578CC2) does test fire every pass.
 *
 * A fresh press now ends the banner: the jingle loop leaves by its own exit
 * ($5772A0, which stops the music), the count runs its remaining passes without
 * waiting a frame for each, so the guest's own code still adds every point, and
 * the fire poll is already answered.
 */
#include "common/state_parts.h"
#include "engine/hw.h"
#include "port/port.h"
#include "port/port_internal.h"

#define LC_TIME_LEFT 0x1Cu /* $1C.w: time still to be counted into the score */
#define LC_NEXT_LEVEL 0x20u
#define LC_NO_BANNER 0x3Cu /* $3C.b: the ending follows; no banner, no fire poll */
#define LC_JINGLE_EXIT 0x005772A0u
#define LC_COUNT_PASS 0x005772B0u /* the count's body, past its $5772A8 frame wait */
#define LC_LEAVE 0x005772DEu      /* past the $5772D6 fire poll */

/* The press has to be a new one: fire is often still down from the move that
 * won the level, and that is not a request to skip. */
static int s_fire_was_up;
static int s_skipping;

static int skip_requested(M68KCtx *ctx) {
    if (MR8(LC_NO_BANNER) != 0) {
        return 0;
    }
    const int fire = hw_get_fire() || hw_get_mouse_lmb();
    if (!fire) {
        s_fire_was_up = 1;
    } else if (s_fire_was_up) {
        s_skipping = 1;
    }
    return s_skipping;
}

/* $577212 — a level is won, the last one included, which has no banner. $20.w is
 * already the next level's number. */
static void native_lc_begin(M68KCtx *ctx) {
    pc_profile_mark_completed(MR16(LC_NEXT_LEVEL) - 1);
    s_fire_was_up = 0;
    s_skipping = 0;
    rt_continue_original(ctx, ctx->image);
}

/* $577296 — end of a jingle pass: `move.w (a7)+,d1`, then loop until the song
 * reaches pattern d1. */
static void native_lc_jingle_pass(M68KCtx *ctx) {
    if (skip_requested(ctx)) {
        ctx->A[7] += 2u; /* the word the pass pushed at $57725A */
        rt_jump(ctx, ctx->image, LC_JINGLE_EXIT);
        return;
    }
    rt_continue_original(ctx, ctx->image);
}

/* $5772CA — `tst.w $1C.w; bne $5772A8`: is there time left to count? */
static void native_lc_count_pass(M68KCtx *ctx) {
    if (skip_requested(ctx) && MR16(LC_TIME_LEFT) != 0) {
        rt_jump(ctx, ctx->image, LC_COUNT_PASS);
        return;
    }
    rt_continue_original(ctx, ctx->image);
}

/* $5772D0 — everything is counted; the fire poll is next. */
static void native_lc_counted(M68KCtx *ctx) {
    if (s_skipping) {
        rt_jump(ctx, ctx->image, LC_LEAVE);
        return;
    }
    rt_continue_original(ctx, ctx->image);
}

void level_complete_register(void) {
    rt_register_override_gp(0x00577212u, native_lc_begin);
    rt_register_override_gp(0x00577296u, native_lc_jingle_pass);
    rt_register_override_gp(0x005772CAu, native_lc_count_pass);
    rt_register_override_gp(0x005772D0u, native_lc_counted);
}

void level_complete_state_parts(void) {
    STATE_PART(s_fire_was_up);
    STATE_PART(s_skipping);
}
