/* invincible.c — the INVINCIBLE cheat, in the game's own terms.
 *
 * Whatever hurts the player takes from the energy word $1C.w, wherever it happens:
 * enemies, traps, landings. Once a frame $57AF74 compares it with last frame's
 * ($10D2(a5)): less means hurt (sound, flicker), nothing left means the death state.
 * During the flicker after a hit, and with the game's own shield (bit 5 of $10AD),
 * the same routine puts the energy back instead. The cheat does that all the time,
 * except that energy won still counts.
 *
 * The energy is meant to run down in two places, which stay: the count into the
 * score after a win ($57731A set) and leaving the title's demo ($1E.w = 8).
 *
 * Deaths that take no energy:
 * - Tile $16, the hidden traps of levels 57 and 58 ($57A950). Covered: walking over
 *   one is harmless.
 * - Tile $1B and the lower limit $F6A(a5): water, pits and the level's bottom row.
 *   They still kill. There is no way out of them, so a player who could not die
 *   there would be stuck. */
#include "port/cheats.h"
#include "port/port_internal.h"

#define ENERGY 0x1Cu
#define ENERGY_BEFORE 0x10D2u /* (a5) */
#define LEVEL_KIND 0x1Eu
#define KIND_DEMO 8u
#define WON_COUNTING 0x0057731Au
#define TRAP_CHECK 0x0057A950u
#define PAST_TRAP_CHECK 0x0057A97Cu
#define ENERGY_SETTLE 0x0057AF74u

static int protects(M68KCtx *ctx) {
    return pc_cheat_invincible() && MR16(LEVEL_KIND) != KIND_DEMO && MR8(WON_COUNTING) == 0;
}

static void native_energy_settle(M68KCtx *ctx) {
    const uint16_t before = MR16(ctx->A[5] + ENERGY_BEFORE);
    if (protects(ctx) && (int16_t)MR16(ENERGY) < (int16_t)before) {
        MW16(ENERGY, before);
    }
    rt_continue_original(ctx, ctx->image);
}

static void native_trap_check(M68KCtx *ctx) {
    if (protects(ctx)) {
        rt_jump(ctx, ctx->image, PAST_TRAP_CHECK);
        return;
    }
    rt_continue_original(ctx, ctx->image);
}

void invincible_register(void) {
    rt_register_override_gp(ENERGY_SETTLE, native_energy_settle);
    rt_register_override_gp(TRAP_CHECK, native_trap_check);
}
