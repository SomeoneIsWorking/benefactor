/* src/port/overrides/pickup.c — native port of the object-PICKUP mechanic (widened).
 *
 * Vanilla: each collectible's per-frame handler collects it only when the player
 * presses FIRE alone ($f80(a5)==$20) AND the player's screen pos is within a tiny,
 * ONE-SIDED window of the item — e.g. X in [objX, objX+$a] (≤10px, one side). That
 * ~10px one-sided horizontal window is why the player could not pick up a key they were
 * touching unless standing right on top of it.
 *
 * There are ~19 collectible handlers (all play the $6c24 "item collected" sound),
 * and they differ a lot past the proximity test: simple ones just clr the object,
 * others animate (a spinning key), others write an inventory list ($109c), others
 * are carry/throw. Re-implementing all 19 byte-for-byte just to enlarge two range
 * constants would be a lot of porting-error surface.
 *
 * So we OWN the part that's actually wrong — the pickup RADIUS — and reuse each
 * item's own (correct, verified) collect routine: the override computes a WIDER,
 * CENTERED pickup zone; when the player is inside it and pressing fire, it invokes
 * the item's original handler with the player presented AT the item, so the item's
 * own narrow proximity test passes and it runs its full normal collect (inventory,
 * animation, sound, tail). Outside the wide zone, the original runs untouched, so
 * vanilla behavior is exactly preserved everywhere else. The player position is
 * restored immediately after. The native owner has no static fallback.
 *
 * Reach: `interact_extend` cfg knob (px, horizontal only). Logging: REPL `pklog`.
 */
#include "common/state_parts.h"
#include "engine/hw.h"
#include "port/config.h"
#include "port/port_internal.h"

#include "gameplay_symbols.h"

/* AXIS NOTE (verified live 2026-06-10, savestate gear repro): the object struct is
 * (a0)+0 = obj X, (a0)+2 = obj Y, and the player pair is $f94 = Y, $f96 = X — the
 * OPPOSITE of what the old comments (and gameplay-engine-map.md) claimed. The first
 * version of this override nudged $f94 toward (a0)+2, i.e. extended reach
 * VERTICALLY, which let the player grab a gear through a platform while hanging
 * under it. The horizontal pair is $f96 ↔ (a0)+0. */

unsigned long g_native_pickup_hits = 0;

/* Per-handler X-window constants, recovered from the retail-image handlers
 * (2026-06-10). Every one of the 30 handlers gates on the SAME pattern:
 *     move.w $f96(a5),d4 ; sub.w d0,d4 ; cmpi.w #range,d4 ; bhi fail
 * with d0 = objX + bias (bias = the addq/subq applied to d0 after its last load).
 * So the handler passes iff  playerX in [objX+bias, objX+bias+range].
 * A NUDGE TO objX IS OUTSIDE THE WINDOW whenever bias > 0 — that was the
 * "window moves instead of widening" bug: pulling the player onto objX
 * overshot past the lower edge, so only players approaching from ≥extend px
 * right got clamped INTO the window. The nudge must target the NEAREST EDGE
 * of the real window, and never move a player who is already inside it.
 * objX source: most read MR16(a0); $595FF4 receives objX in d0 from its
 * caller; $59B0B0 reads it from $84(a0).
 * Biases are PATH-verified (a linear scan over the listing double-counts addq's
 * from mutually exclusive paths — $58A828 has one addq #8 per path, true bias 8;
 * $589572/$5876C4's subq's sit on paths that jump away before the compare, true
 * bias 0). $58BCF2 does `add.w (a3),d0` on every path (dynamic base) — its window
 * can't be tabled, so it has NO entry here and is never nudged (vanilla reach).
 * $595FE4 is the DISPATCH ENTRY of the lever family whose interior label $595FF4
 * was wrapped alone at first (the walker calls $595FE4, so the override/extension
 * never fired for those levers). */

/* Every collectible handler: bias and range of its window. */
#define ITEMS(X)                                                                                   \
    X(586B1C, 4, 8)                                                                                \
    X(586B2A, 4, 8)                                                                                \
    X(586C10, 4, 8)                                                                                \
    X(586C1E, 4, 8)                                                                                \
    X(586D14, -4, 12)                                                                              \
    X(586E6C, 0, 16)                                                                               \
    X(586ECC, 0, 16)                                                                               \
    X(586F9C, 0, 9)                                                                                \
    X(587006, 4, 8)                                                                                \
    X(5870CE, 0, 16)                                                                               \
    X(5871F4, 0, 16)                                                                               \
    X(587272, 3, 8)                                                                                \
    X(58733A, 0, 12)                                                                               \
    X(58743C, 0, 16)                                                                               \
    X(5874FE, 0, 16)                                                                               \
    X(587554, 0, 16)                                                                               \
    X(587616, 0, 16)                                                                               \
    X(58766E, 0, 16)                                                                               \
    X(5876C4, 0, 16)

/* Every interactable one (lever, switch, door): where its list draws. */
#define LEVERS(X)                                                                                  \
    X(589572, GAMEPLAY_character_draw)                                                             \
    X(589642, GAMEPLAY_character_draw)                                                             \
    X(58A828, GAMEPLAY_character_draw)                                                             \
    X(58BCF2, GAMEPLAY_character_draw)                                                             \
    X(58BF24, GAMEPLAY_character_draw)                                                             \
    X(595FE4, GAMEPLAY_object_draw)                                                                \
    X(595FF4, GAMEPLAY_object_draw)                                                                \
    X(596064, GAMEPLAY_object_draw)                                                                \
    X(59610A, GAMEPLAY_object_draw)                                                                \
    X(597548, GAMEPLAY_object_draw)                                                                \
    X(597892, GAMEPLAY_object_draw)                                                                \
    X(59B0B0, GAMEPLAY_rope_segment)

typedef enum { OBJX_A0 = 0, OBJX_D0, OBJX_A0_84 } ObjXSrc;
static const struct {
    uint32_t addr;
    int bias, range;
    ObjXSrc src;
} s_xwin[] = {{GAMEPLAY_lever_589572, 0, 16, OBJX_A0},
              {GAMEPLAY_lever_589642, -8, 16, OBJX_A0},
              {GAMEPLAY_lever_58A828, 8, 16, OBJX_A0},
              {GAMEPLAY_lever_58BF24, -32, 48, OBJX_A0},
              {GAMEPLAY_lever_595FE4, 4, 10, OBJX_A0},
              {GAMEPLAY_lever_595FF4, 4, 10, OBJX_D0},
              {GAMEPLAY_lever_596064, 4, 10, OBJX_A0},
              {GAMEPLAY_lever_59610A, 4, 10, OBJX_A0},
              {GAMEPLAY_lever_597548, 0, 16, OBJX_A0},
              {GAMEPLAY_lever_597892, 4, 8, OBJX_A0},
              {GAMEPLAY_lever_59B0B0, -8, 20, OBJX_A0_84},
#define ITEM_WINDOW(hex, bias, range) {GAMEPLAY_item_##hex, bias, range, OBJX_A0},
              ITEMS(ITEM_WINDOW)
#undef ITEM_WINDOW
};

/* Compute the nudged player X for `addr`'s handler. WE own the interaction
 * zone (the handler's window stays only the delivery mechanism): the player
 * can interact when within `extend` px of the OBJECT'S 16px TILE
 * ([objX, objX+16] — every interactable/collectible is one tile wide), not of
 * the handler's window. The vanilla windows are arbitrary offset slices of
 * the tile (the lever's is [objX+4, objX+12] — standing 2px left of the
 * sprite is 6px out of the window), so measuring reach from the window made
 * the feel uneven per object. In zone → return a point inside the handler's
 * window (clamp) so its own check passes; outside → px unchanged (vanilla;
 * note extend==0 never reaches here, so vanilla stays bit-exact). */
static int nudged_px(M68KCtx *ctx, uint32_t addr, int px, int extend) {
    for (unsigned i = 0; i < sizeof s_xwin / sizeof s_xwin[0]; i++) {
        if (s_xwin[i].addr != addr) {
            continue;
        }
        int objX;
        switch (s_xwin[i].src) {
        case OBJX_D0:
            objX = (int16_t)ctx->D[0];
            break;
        case OBJX_A0_84:
            objX = (int16_t)MR16(ctx->A[0] + 0x84u);
            break;
        default:
            objX = (int16_t)MR16(ctx->A[0]);
            break;
        }
        if (px < objX - extend || px > objX + 16 + extend) {
            return px; /* out of reach: vanilla          */
        }
        int lo = objX + s_xwin[i].bias, hi = lo + s_xwin[i].range;
        if (px < lo) {
            return lo;
        }
        if (px > hi) {
            return hi;
        }
        return px; /* already inside the window      */
    }
    return px; /* unknown handler: never touch   */
}

/* Extra HORIZONTAL (X) pickup/interaction reach, in pixels, ON TOP of each handler's
 * own vanilla window. Single knob "interact_extend", resolved live each frame through
 * the unified config (ENV > REPL `cfg` > benefactor.json > 0). Vertical reach is left
 * exactly as the original game. */

/* One-trigger-per-press latch (interactables only). Levers are one-shot toggles, so
 * holding the interact key must NOT re-fire across frames. Consumed only when a trigger
 * actually changes the object's state; rearmed when the key releases. Collectibles
 * (latch=0) keep firing each frame (they vanish on collect, so there's no flip-flop). */
static int s_interact_consumed = 0;

/* The guest's object walkers jump to a handler, with their registers on the stack,
 * and the handler ends by jumping to the draw of its list: this is the only way out
 * of each one wrapped here. */

/* Native interaction-reach extension around the engine's object-driven handlers.
 *
 * Each collectible/interactable handler reads the player ($f94/$f96) + its own object
 * coords, gates on FIRE ($f80==$20) within a narrow proximity window, then runs its
 * collect/toggle. We keep those handlers (re-implementing ~30 of them byte-for-byte to
 * change two constants would be pure porting risk) but OWN the interaction decision:
 *   - drive it from the INTERACT key, never FIRE — so FIRE stays free for the long-jump
 *     (when the key is up, the fire bit is cleared for the handler, so FIRE can never
 *     pick up or toggle); and
 *   - extend the player's HORIZONTAL reach by `extend` px: nudge the player's apparent X
 *     toward the object by up to `extend` before the handler runs, so the handler's OWN
 *     (unchanged) window triggers `extend` px sooner, symmetrically on both sides. Y is
 *     never touched, so vertical reach is exactly the original.
 * $f80/$f94 are restored immediately after the handler runs. latch=1 (levers) fires once
 * per key press (consumed on a real state change); latch=0 (collectibles) every frame. */
static void interact_wide(M68KCtx *ctx, uint32_t addr, uint32_t draw, int latch) {
    const int extend = interact_extend_px();

    /* VANILLA controls: keep FIRE as the trigger and the handler's own semantics —
     * only EXTEND the horizontal reach by `extend` px (nudge the player toward the
     * object while fire is held so the handler's narrow window triggers sooner). No
     * fire-clearing, no latch; with extend==0 this is a pure passthrough. This is why
     * interact_extend works whether or not modern controls are on. */
    if (!pc_modern_any()) {
        uint16_t s_f80 = MR16(GAMEPLAY_player_command);
        uint16_t s_f96 = MR16(GAMEPLAY_player_screen_x);
        if (extend > 0 && (s_f80 & 0x20)) { /* fire held → reach further    */
            int px = (int16_t)s_f96;
            int npx = nudged_px(ctx, addr, px, extend);
            MW16(GAMEPLAY_player_screen_x, (uint16_t)npx);
            benefactor_log_write(BENEFACTOR_LOG_DEBUG, "override",
                                 "[interact-v] $%06X a0=%06X objX=%d objY=%d "
                                 "px=%d py=%d npx=%d\n",
                                 addr, ctx->A[0], (int)(int16_t)MR16(ctx->A[0]),
                                 (int)(int16_t)MR16(ctx->A[0] + 2u), px,
                                 (int)(int16_t)MR16(GAMEPLAY_player_screen_y), npx);
        }
        rt_call_until(ctx, ctx->image, draw);
        MW16(GAMEPLAY_player_screen_x, s_f96); /* restore X (f80 untouched)    */
        return;
    }

    int interact = hw_get_interact();
    if (!interact) {
        s_interact_consumed = 0; /* key released → rearm latch */
    }

    if (latch && pc_cfg_bool("interact_scan", 0)) {
        static uint32_t seen[32];
        static int nseen = 0;
        int known = 0;
        for (int i = 0; i < nseen; i++) {
            if (seen[i] == addr) {
                known = 1;
            }
        }
        if (!known && nseen < 32) {
            seen[nseen++] = addr;
            benefactor_log_write(BENEFACTOR_LOG_DEBUG, "override",
                                 "[interact-scan] $%06X a0=%06X objX=%d objY=%d st4=%04X\n", addr,
                                 ctx->A[0], (int)(int16_t)MR16(ctx->A[0] + 2u),
                                 (int)(int16_t)MR16(ctx->A[0] + 0u), MR16(ctx->A[0] + 4u));
        }
    }

    int active = interact && !(latch && s_interact_consumed);

    uint16_t s_f80 = MR16(GAMEPLAY_player_command);
    uint16_t s_f96 = MR16(GAMEPLAY_player_screen_x);
    if (active) {
        int px = (int16_t)s_f96;
        MW16(GAMEPLAY_player_screen_x, (uint16_t)nudged_px(ctx, addr, px, extend));
        MW16(GAMEPLAY_player_command, 0x20); /* present interact as fire     */
    } else if (hw_get_fire_vanilla() && (s_f80 & 0x20)) {
        /* Fire held on a VANILLA-scheme device (mixed setups: e.g. modern pad +
         * vanilla keyboard, or the harness's forced fire): keep the original
         * fire-interacts semantics, with the same reach extension. */
        if (extend > 0) {
            MW16(GAMEPLAY_player_screen_x, (uint16_t)nudged_px(ctx, addr, (int16_t)s_f96, extend));
        }
    } else {
        MW16(GAMEPLAY_player_command, (uint16_t)(s_f80 & ~0x20)); /* modern FIRE never interacts */
    }

    uint32_t pre0 = MR32(ctx->A[0]);      /* obj +0/+2 (coords / active)  */
    uint32_t pre4 = MR32(ctx->A[0] + 4u); /* obj +4/+6 (state)            */
    rt_call_until(ctx, ctx->image, draw);
    int triggered = active && (MR32(ctx->A[0]) != pre0 || MR32(ctx->A[0] + 4u) != pre4);

    MW16(GAMEPLAY_player_command, s_f80); /* restore input                */
    MW16(GAMEPLAY_player_screen_x, s_f96);
    if (triggered) {
        if (latch) {
            s_interact_consumed = 1; /* one toggle per key press     */
        }
        g_native_pickup_hits++;
        benefactor_log_write(BENEFACTOR_LOG_DEBUG, "override",
                             "[interact] $%06X triggered (extend=%d)\n", addr, extend);
    }
}

/* Resolve the horizontal-extend knob LIVE (ENV > REPL > JSON > 0), so a runtime
 * `cfg interact_extend N` takes effect on the next frame with no restart. */
int interact_extend_px(void) {
    int e = pc_cfg_int("interact_extend", 0);
    return e < 0 ? 0 : e;
}

/* Thin per-handler thunks (the override dispatch can't pass the address). */
#define ITEM_THUNK(hex, bias, range)                                                               \
    static void native_pickup_##hex(M68KCtx *ctx) {                                                \
        interact_wide(ctx, GAMEPLAY_item_##hex, GAMEPLAY_character_draw, 0);                       \
    }
ITEMS(ITEM_THUNK)
#undef ITEM_THUNK

/* Interactable (lever/switch/door) handlers — each reads its object coords from
 * (a0) and gates on fire+proximity like a collectible, but toggles/triggers instead
 * of being collected (so: latched, one trigger per interact-key press).
 *
 * NOTE: $579690 is deliberately NOT here — despite gating on $f80==$20 it is the
 * PLAYER input/movement handler (lea $f70(a5),a0; reads $f90/$fa4), so wrapping it
 * would clear the player's fire bit every frame and break jump/throw. Only handlers
 * that read a real world object via `movem.w (a0)` belong here. */
#define LEVER_THUNK(hex, draw)                                                                     \
    static void native_interact_##hex(M68KCtx *ctx) {                                              \
        interact_wide(ctx, GAMEPLAY_lever_##hex, draw, 1);                                         \
    }
LEVERS(LEVER_THUNK)
#undef LEVER_THUNK

/* ── $57EA76 — MERRY-MAN pickup pose-action ──────────────────────────────────
 * Reached from the player handler $579690's FIRE pose dispatch (verified live:
 * `pcwatch $57FD82` at the pickup attributes the $f70 lift-action install
 * ($57A018) to this function). Gates on d4 bit14 — the "merry man here"
 * collision flag the player handler computes. The carry STATE is $109c(a5)
 * (see native_hands_full below); the held MM record handler becomes $57C4E2
 * and tracks the player. NOTE: $1094(a5) is the ITEM carry only — a held
 * merry man does NOT set it; and $fa2 bit15 latches on first pickup but never
 * clears on drop (NOT a carry flag).
 *
 * CAVEAT (verified live): the real lift path is the INLINE double-emitted copy
 * of this code inside the player handler ($579750 chain) — this entry override
 * never fires for it, so it CANNOT gate bare modern fire by itself. The actual
 * modern-fire block is modern_command (player_command.c), which also asks for
 * the one frame of fire that makes the interact key trigger the pickup. This override stays
 * registered as defense-in-depth for any path that DOES rt_call $57EA76: same policy (strip d4
 * bit14 for empty-handed bare modern fire). */
/* Carrying a merry man: bit14 of $10AC(a5) (mirror at $10B6). Verified live
 * (2026-06-10, savestate on top of an idle MM): $10AC = $0002 free → $4002
 * across the lift → $0002 after the fire-drop, and again 0 after walking away.
 *
 * $109c(a5) was FALSIFIED as a carry flag (the previous version of this
 * function): it is the LIFT-CANDIDATE descriptor — set ($580118) by the idle
 * MM handler ($57C13A) while a liftable MM overlaps the player, and 0 WHILE
 * the man is actually carried. Reading it as "hands full" inverted both
 * modern-control gates (interact pickup blocked / bare fire allowed exactly
 * when a fresh MM was underfoot — the bug where the pickup key inverted after a drop).
 * The engine also consumes $109c as the lift linkage: poking it to 0 before
 * a lift produced a frozen, detached MM record. Do not write it.
 * ($1094 covers only items; $fa2 bit15 latches on first lift, never clears.) */
int native_hands_full(M68KCtx *ctx) {
    return (MR16(GAMEPLAY_player_flags) & 0x4000u) != 0;
}

void native_mm_pickup_gate(M68KCtx *ctx) {
    if ((ctx->D[4] & 0x4000u)) {
        benefactor_log_write(BENEFACTOR_LOG_DEBUG, "override",
                             "[mm] $57EA76 d4=%08X held=%d int=%d vfire=%d\n", ctx->D[4],
                             native_hands_full(ctx), hw_get_interact(), hw_get_fire_vanilla());
    }
    /* Strip the "thing here" flag for BARE modern fire in EVERY carry state:
     * empty-handed it blocks the lift, while carrying it blocks the LET-GO
     * (verified live 2026-06-10: the fire let-go of a held MM runs through
     * THIS rt-called entry — pcwatch attributed the $108e=$28 write at
     * $57EA7C to it — unlike the lift, which uses the inline twin and is
     * blocked in modern_command, player_command.c). The interact
     * bridge presents fire WITH hw_get_interact() still true, so it always
     * passes; vanilla-device fire keeps its original semantics. */
    if (pc_modern_any() && !(hw_get_interact() || hw_get_fire_vanilla())) {
        ctx->D[4] &= ~0x4000u;
    }
    rt_continue_original(ctx, ctx->image);
}

void pickup_register(void) {
    rt_register_override_gp(GAMEPLAY_merry_man_lift_check, native_mm_pickup_gate);
#define ITEM_REGISTER(hex, bias, range)                                                            \
    rt_register_override_gp(GAMEPLAY_item_##hex, native_pickup_##hex);
    ITEMS(ITEM_REGISTER)
#undef ITEM_REGISTER
}

/* Interactable (lever/switch/door) handlers — same widening, latched (one-shot). */
void interact_register(void) {
#define LEVER_REGISTER(hex, draw)                                                                  \
    rt_register_override_gp(GAMEPLAY_lever_##hex, native_interact_##hex);
    LEVERS(LEVER_REGISTER)
#undef LEVER_REGISTER
}

/* ── Identification scan (PICKUP_SCAN=1) ───────────────────────────────────────
 * Log the first dispatch of each collectible handler in a level (the object list
 * dispatches the FULL set every frame), then delegate — to see which handler each
 * item is. Used to confirm e.g. $586C10 is the universal key/item. */
#define ITEM_SCAN(hex, bias, range)                                                                \
    static void pkscan_##hex(M68KCtx *ctx) {                                                       \
        static int seen = 0;                                                                       \
        if (!seen) {                                                                               \
            seen = 1;                                                                              \
            benefactor_log_write(                                                                  \
                BENEFACTOR_LOG_DEBUG, "override", "[pkscan] $" #hex " objX=%d objY=%d\n",          \
                (int)(int16_t)MR16(ctx->A[0] + 2u), (int)(int16_t)MR16(ctx->A[0]));                \
        }                                                                                          \
        rt_continue_original(ctx, ctx->image);                                                     \
    }
ITEMS(ITEM_SCAN)
#undef ITEM_SCAN

void pickup_register_scan(void) {
#define ITEM_REGISTER_SCAN(hex, bias, range)                                                       \
    rt_register_override_gp(GAMEPLAY_item_##hex, pkscan_##hex);
    ITEMS(ITEM_REGISTER_SCAN)
#undef ITEM_REGISTER_SCAN
}

void pickup_state_parts(void) {
    STATE_PART(s_interact_consumed);
}
