/* src/port/overrides/boot.c — Boot-time animation overrides (native PC C, no M68K emulation) */
#include "common/state_parts.h"
#include "engine/disk_boot.h"
#include "engine/gameplay_handoff.h" /* $150 loader-body low-memory init */
#include "engine/hw.h"
#include "engine/overlay_load.h" /* shared pure overlay loaders */
#include "port/frame_accounting.h"
#include "port/overlay_ui.h"
#include "port/port.h"
#include "port/port_internal.h"
#include "runtime/guest_runtime.h"

#include "gameplay_symbols.h"
#include "loader_symbols.h"
#include "main_symbols.h"
#include "ram_symbols.h"
#include "title_symbols.h"

/* Step a single 12-bit Amiga color one nibble-step toward its target.
 * Each of the R/G/B 4-bit channels moves ±1 per call. */
static uint16_t color_step(uint16_t src, uint16_t dst) {
    uint16_t sb = src & 0x00Fu, db = dst & 0x00Fu;
    uint16_t sg = src & 0x0F0u, dg = dst & 0x0F0u;
    uint16_t sr = src & 0xF00u, dr = dst & 0xF00u;

    if (dr != sr) {
        dr = (dr > sr) ? (uint16_t)(dr - 0x100u) : (uint16_t)(dr + 0x100u);
    }
    if (dg != sg) {
        dg = (dg > sg) ? (uint16_t)(dg - 0x010u) : (uint16_t)(dg + 0x010u);
    }
    if (db != sb) {
        db = (db > sb) ? (uint16_t)(db - 0x001u) : (uint16_t)(db + 0x001u);
    }

    return (uint16_t)(dr | dg | db);
}

/* Native replacement for the original retail-image routine at $0074DC.
 * Processes count+1 color entries:
 *   - reads source color from src (advances by 2 each entry)
 *   - reads+writes dest color at dst (advances by stride each entry)
 *   - steps each R/G/B nibble 1 step toward source */
static void anim_step_colors(uint32_t src, uint32_t dst, int16_t stride, int16_t count) {
    for (int16_t i = count; i >= 0; i--) {
        uint16_t s = r16(src);
        src += 2;
        w16(dst, color_step(s, r16(dst)));
        dst = (uint32_t)((int32_t)dst + (int32_t)stride);
    }
}

/* ─────────────────────────────────────────────────────────────────────────────
 * $0074AA — boot-animation / palette-fade iterator (native C replacement).
 *
 * Faithful reimplementation of the M68K routine at $74AA, which the original retail-image
 * screen handlers ($3218/$31C2/$366A) call ONCE per fade and expect to BLOCK
 * for the whole multi-frame ramp:
 *
 *   outer = (a4)+                       ; pass count        -> $2216(a5)
 *   per pass (outer times):
 *     d7 = (a3)+                        ; delay word ($74B0)
 *     wait (delay+1) vblank frames      ; btst toggle x dbra ($74B2-$74C2)
 *     for each 12-byte entry until a 0 longword terminator:
 *       step every R/G/B nibble one step toward its source colour ($74C6-$74D2)
 *
 * So the palette ramps one nibble per pass and the whole fade spans
 * outer*(delay+1) frames (typically 16*2 = 32). The earlier version skipped the
 * waits and ran every pass at once, collapsing the fade to a single frame — the
 * logo fade-ins/outs were invisible and fire appeared to skip instantly.
 *
 * hw_vblank_wait() yields one frame through the game coroutine (same mechanism
 * the original retail-image hold loops use), so each pass advances the displayed frame.
 *
 * Animation table layout at A4:
 *   [outer_count : 16][delay : 16]
 *   entries, each 12 bytes: [src_ptr:32][dst_ptr:32][stride:16s][count:16s]
 *   [terminator : 32 = 0]
 * Colors accumulate in the copper list across passes — do NOT restore them in
 * native_rebuild_copper_static().
 * ───────────────────────────────────────────────────────────────────────────── */
/* Runs on the game thread, so the per-pass vblank wait is a plain BLOCKING
 * hw_vblank_wait() — it blocks the game thread one frame and the host releases
 * it, exactly like the original retail-image hold loops. Its place in the ramp is in
 * g_state, so a saved state resumes it. */
void native_boot_anim_iterator(M68KCtx *ctx) {
    uint32_t a4 = ctx->A[4];
    uint16_t outer = r16(a4);
    a4 += 2; /* a4 -> delay word */
    if (outer > 256) {
        outer = 256;
    }
    w16(MAIN_boot_animation_passes, outer);
    uint16_t delay = r16(a4); /* per-pass vblank delay (constant) */

    /* This animation IS the boot logo fade, and its length is the screen's:
     * outer passes of (delay + 1) frames each. If the frames do not actually
     * pass, every colour step lands in one displayed frame and the fade is
     * gone — so the tail of this function reports asked-for against paid. */
    const uint32_t frame_before = pc_game_frame_num();

    if (!hw_wait_resumed()) {
        g_state.fade_pass = 0;
        g_state.fade_frame = 0;
    }
    for (; g_state.fade_pass < outer; g_state.fade_pass++) {
        /* $74B2-$74C2: wait (delay+1) vblank frames before stepping the palette. */
        for (; g_state.fade_frame <= delay; g_state.fade_frame++) {
            hw_vblank_wait();
        }
        g_state.fade_frame = 0;

        uint32_t a3 = a4 + 2; /* skip delay word -> first entry */
        for (int guard = 0; guard < 500; guard++) {
            uint32_t src = r32(a3);
            a3 += 4;
            uint32_t dst = r32(a3);
            a3 += 4;
            int16_t stride = (int16_t)r16(a3);
            a3 += 2;
            int16_t count = (int16_t)r16(a3);
            a3 += 2;
            anim_step_colors(src, dst, stride, count);
            if (r32(a3) == 0) {
                break; /* longword 0 = end of entry list */
            }
        }
    }

    benefactor_log_write(BENEFACTOR_LOG_DEBUG, "boot-anim",
                         "palette animation done: %u frames for %u passes of %u (wanted %u)",
                         pc_game_frame_num() - frame_before, outer, delay + 1u,
                         outer * (delay + 1u));

    ctx->A[4] = a4; /* matches $74AA: a4 past outer_count */
}

/* Native replacement for $6D714 — the runtime disk-overlay loader.
 *
 * The original relocates its body to $150 and walks a descriptor table at
 * $6DEBA; with d0=1 it loads section 1 (the gameplay overlay): two chunks from
 * Disk.1 (one raw, one ATN!-crunched), then jumps into the loaded code via a
 * pointer at $104.  Decoded + byte-exact validated (see OVERLAY_TEST).
 *
 * We reproduce that natively: load both chunks, flip the runtime to the
 * gameplay image (g_overlay_active selects its image-qualified overrides), and enter
 * at $3330. */
/* Load + decrunch the gameplay overlay into chip RAM and flip to the gp bank.
 * Does NOT enter the code — callers choose how to transfer control.
 *
 * IMPORTANT: replicate the `$6D714` block-copy that the original loader does
 * BEFORE jumping into its own relocated body at `$150`. The copy moves
 * $1504 words = 10760 bytes from `$6D734` to `$150..$2A57`. This is not
 * cosmetic relocation: data words inside that source block end up at low-RAM
 * fixed addresses the gameplay engine later reads. Confirmed concrete
 * example: `$1890.w` gets its `$0200` value from this copy (source at
 * `$6EE74`). Without the copy `$1890 = 0`, and `$59AC38`'s level-identity
 * `cmp` at `$59AC56` takes the wrong branch into `jmp(a0)` over data
 * (the W6L2 cold-boot crash).
 *
 * The copy goes IN-PLACE in the post-decrunch chip RAM, so the source bytes
 * at `$6D734` must be the pristine boot-decrunch image when we copy —
 * overlay_load.c's loader_block_copy() re-decrunches it itself. */
void native_overlay_load(void) {
    /* Pure load lives in overlay_load.c (shared with the standalone bank dumper).
     * It re-decrunches the boot image itself before the $6D734 -> $150 block
     * copy, so it is safe from ANY state (boot, exit-to-menu after gameplay
     * reused $6E000+, retry, …). */
    overlay_load_title();
    g_pc_screen = PC_SCR_OVERLAY;
}

void native_overlay_loader(M68KCtx *ctx) {
    native_overlay_load();
    rt_activate_image(ctx, BENEFACTOR_IMAGE_TITLE);
    pc_register_wait_idioms(BENEFACTOR_IMAGE_MASK_TITLE, 0u, (uint32_t)RT_MEM_SIZE);
    benefactor_log_write(BENEFACTOR_LOG_DEBUG, "override",
                         "[overlay-loader] title overlay loaded; entering $3330 (flow=%d)\n",
                         pc_on_game_thread());
    /* Off the game flow this runs on the title interrupt, which owns neither the
     * flow's PC nor its stack: jumping here left the flow executing an image that
     * no longer exists, and it unwound with `image-replaced`. Ask the host to
     * restart it at the poster entry — the same hand-off exit-to-menu uses. */
    if (!pc_on_game_thread()) {
        g_pc_enter_title = 1;
        rt_exit_to_host(ctx);
        return;
    }
    /* Enter the gameplay code (sets a5=$511E itself). */
    rt_jump(ctx, ctx->image, TITLE_title_start);
}

/* Override for $000150 — the loader body the game relocated to low memory and
 * calls from the title interrupt to start the game. We can't enter gameplay
 * here (we're on the IRQ-delivery call stack, not the game coroutine), so load
 * the overlay and ask pc_step_coro to restart the coroutine into $3330. d0 is
 * the section index; section 1 is the gameplay overlay. */
/* Reproduce the d0=0 disk-overlay load NATIVELY into g_mem (8MB, so $577000 is
 * valid free space). Descriptor @ $8D6: 3 Disk.1 chunks, disk byte-offset =
 * diskparam>>8, all ATN!-crunched. ch0=reloc table @ $6E000; ch1=code/data @
 * $3330; ch2=code @ $577000 (relocated using ch0). Entry = $577000.
 * VERIFIED: $577000 disassembles to a clean gameplay init routine (move #$2700,sr;
 * set up DMACON/INTENA/vectors), so load+decrunch+relocation are correct. */
void native_overlay_load_d0(void) {
    /* Pure load (3 ATN! chunks + 2-pass relocation) lives in overlay_load.c,
     * behind the retained disk/image owner. It re-decrunches the boot image
     * before the $6D714 block copy, so re-entry from a state where gameplay
     * already reused $6E000+ (retry, level select after play) stays correct. */
    overlay_load_gameplay();
    g_pc_screen = PC_SCR_OVERLAY;
    rt_activate_image(NULL, BENEFACTOR_IMAGE_GAMEPLAY);
    pc_register_wait_idioms(BENEFACTOR_IMAGE_MASK_GAMEPLAY, 0u, (uint32_t)RT_MEM_SIZE);
}

/* Override for $000150 — the loader body the game relocated to low memory and
 * calls from the title to start the game. The d0=0 overlay load is implemented
 * + verified (native_overlay_load_d0), entry = $577000. BUT $577000 is
 * runtime-loaded fast-RAM code that must execute through the image-qualified
 * runtime boundary. Until that boundary exists this owner cannot resume the
 * retail entry point. */
/* Gameplay overlay's disk reader at $577B8C (jsr -$7286(a5), a5=$57EE12). The
 * "ACCESSING!" screen calls it to stream level data off disk via raw MFM, which
 * PC doesn't emulate. Reproduce natively: d0 = source (offset<<8 | disk-1),
 * d1 = length, d2 = dest; read linearly from the WHDLoad image, report success. */
void native_gp_disk_read(M68KCtx *ctx) {
    uint32_t src = ctx->D[0], len = ctx->D[1], dest = ctx->D[2];
    uint32_t off = src >> 8;
    int disk = (int)(src & 0xFFu) + 1;
    int rc = disk_boot_load(disk, off, dest, len);
    benefactor_log_write(BENEFACTOR_LOG_DEBUG, "override",
                         "[gp-disk-read] disk%d off=$%06X len=$%06X dest=$%06X rc=%d\n", disk, off,
                         len, dest, rc);
    ctx->D[0] = 0; /* success: caller does neg.w d0; bmi error -> d0=0 continues */
    (void)rt_return_from_native(ctx);
}

#include <string.h>

/* $577E96 — the in-game level-segment decruncher. Both retail "ATN!" and
 * fan-made "IMP!" segments use the same maintained native decrunch owner as
 * the overlay loader. Keeping this data transform out of the 68000 interpreter
 * avoids spending nearly a million interpreted instructions per segment while
 * preserving the guest JSR continuation. */
void native_level_decrunch(M68KCtx *ctx) {
    uint32_t magic = MR32(ctx->A[0]);
    if (magic == 0x41544E21u || magic == 0x494D5021u) { /* "ATN!" or "IMP!" */
        uint32_t n = atn_decrunch(ctx->A[0]);
        benefactor_log_write(BENEFACTOR_LOG_DEBUG, "override",
                             "[lvl-decrunch] magic=$%08X at $%06X -> %u bytes\n", magic, ctx->A[0],
                             n);
        (void)rt_return_from_native(ctx);
        return;
    }
    rt_continue_original(ctx, ctx->image);
}

/* Native port of the title-bank glyph blitter at $0049B6 — the routine
 * the menu uses to draw "PLAY GAME" / "ENTER PASSWORD" / "LOAD EXTRA
 * LEVELS" onto the menu bitmap. Once it's ours we can do whatever
 * substitution we want before the blit runs.
 *
 * Algorithm (faithfully translated from the M68K disassembly):
 *   a2 = ASCII string ptr (null-terminated), post-incremented
 *   a1 = pixel destination (bitplane base byte)
 *   d6 = 2nd-column shift offset (caller-provided)
 *   a0 = font glyph base = $1BB30 (16 rows x 86 bytes per row, char_idx
 *        = ascii - $20 indexes into each row)
 *
 *   for each char in (a2)+:
 *     a4 = font + (char - $20)
 *     a3 = a1
 *     for row = 0..15:
 *       d0 = (a4)
 *       OR d0 into 5 bitplanes at $00/$28/$50/$78/$A0 of (a3)
 *       ror #1, d0
 *       OR d0 into (a3, d6.w)
 *       not d0, AND into $28(a3, d6.w)
 *       a4 += $56  ; next row of glyph data
 *       a3 += $C8  ; next row of bitmap
 *     a1 += 1     ; advance one char-column
 *
 * This is a faithful native port of the blitter — it renders exactly the
 * string the engine passes. (The old cursor-1 "ENTER PASSWORD"->"LEVEL SELECT"
 * label swap was removed; LEVEL SELECT is now layered on the faithful menu in
 * src/port/overrides/boot.c, where the menu item itself is changed rather than the glyphs.) */
/* Page base of the menu's page-1 art (set by native_menu_art_unpack); the captured
 * CONTINUE position is relative to this. */
static uint32_t s_menu_page_base = RAM_title_page;

void native_menu_glyph_blit(M68KCtx *ctx) {
    uint32_t orig_a2 = ctx->A[2];

    /* Read up to 31 chars + null. */
    char buf[32] = {0};
    int len = 0;
    while (len < 31) {
        uint8_t c = MR8(orig_a2 + (uint32_t)len);
        if (c == 0) {
            break;
        }
        buf[len++] = (char)c;
    }
    const char *render = buf;

    /* Capture the CONTINUE item's on-page position so the subtext overlay can
     * anchor under it (content px = byte-col*8, row), regardless of widescreen. */
    if (!strcmp(buf, "CONTINUE")) {
        uint32_t a1c = ctx->A[1];
        if (a1c >= s_menu_page_base && a1c < s_menu_page_base + 0xC8u * 282u) {
            uint32_t off = a1c - s_menu_page_base;
            g_menu_continue_x = (int)(off % 0xC8u) * 8;
            g_menu_continue_y = (int)(off / 0xC8u);
        }
    }

    benefactor_log_write(BENEFACTOR_LOG_TRACE, "glyph", "a2=$%06X a1=$%06X d6=%d str=\"%s\"",
                         orig_a2, ctx->A[1], (int)(int16_t)(uint16_t)ctx->D[6], buf);

    const uint32_t font_base = TITLE_title_font;
    uint32_t a1 = ctx->A[1];
    int16_t d6 = (int16_t)(uint16_t)ctx->D[6];

    for (int ci = 0; render[ci]; ci++) {
        uint8_t c = (uint8_t)render[ci];
        uint32_t a4 = font_base + (uint32_t)(c - 0x20);
        uint32_t a3 = a1;

        for (int row = 0; row < 16; row++) {
            uint8_t d0 = MR8(a4);
            MW8(a3, MR8(a3) | d0);
            MW8(a3 + 0x28u, MR8(a3 + 0x28u) | d0);
            MW8(a3 + 0x50u, MR8(a3 + 0x50u) | d0);
            MW8(a3 + 0x78u, MR8(a3 + 0x78u) | d0);
            MW8(a3 + 0xA0u, MR8(a3 + 0xA0u) | d0);

            /* ror.b #1, d0 — rotate right by 1. */
            d0 = (uint8_t)((d0 >> 1) | ((d0 & 1) << 7));

            uint32_t addr_d6 = a3 + (uint32_t)(int32_t)d6;
            uint32_t addr_d6_p28 = a3 + 0x28u + (uint32_t)(int32_t)d6;
            MW8(addr_d6, MR8(addr_d6) | d0);
            MW8(addr_d6_p28, MR8(addr_d6_p28) & (uint8_t)~d0);

            a4 += 0x56u;
            a3 += 0xC8u;
        }
        a1 += 1u;
    }

    /* Engine's exit state: a2 advanced past the null. Even though we used
     * a substituted string for rendering, the caller's a2 should reflect
     * "consumed" the original string. */
    ctx->A[2] = orig_a2 + (uint32_t)len + 1u;
    ctx->A[1] = a1;
}

/* Title-menu cursor handlers — direct C ports of $003C5A (DOWN) and
 * $003C88 (UP). See the comment in pc_register_overrides() for the
 * disassembly each one mimics. */
/* Native main-menu fire-dispatch at original address $0039D0. Reached when fire was
 * pressed on the main-menu (the original code's $0039BC: btst #5,d0; bne
 * $39D0 — only branches here when the "select" bit is set). cursor =
 * -$18BE(a5) — 0=PLAY GAME, 1=(was PASSWORD, now LEVEL SELECT), 2=LOAD
 * EXTRA LEVELS.
 *
 * Mapping:
 *   cursor 0 -> PLAY GAME      -> rt_jump($150) overlay loader
 *   cursor 1 -> LEVEL SELECT   -> rt_jump($150) using $20.w as set by
 *                                 F2/F3 hotkeys. The original engine path
 *                                 would have run a password-entry screen
 *                                 here and rewritten $20.w to 1 — by
 *                                 intercepting BEFORE that, our F2/F3
 *                                 selection survives.
 *   cursor 2 -> LOAD EXTRA LVL -> needs Disk.4 (see [[project-disk4-extra-levels]]).
 *                                 For now, return to the menu loop top so
 *                                 the user can pick a different row.
 *
 * This override replaces the original routine at $0039D0; the menu's per-frame
 * setup (drawing, audio, copper) still runs through original address $003872 each
 * frame, only the final fire-dispatch is ours. */
void native_main_menu_fire_dispatch(M68KCtx *ctx) {
    uint16_t cursor = MR16(TITLE_title_menu_cursor);

    if (cursor == 1u) {
        /* LEVEL SELECT — open the interactive picker. The user picks a
         * level here (joy UP/DOWN cycles 1..60, FIRE confirms), THEN we
         * do the gameplay hand-off. The engine's per-frame work (audio,
         * music, copper) keeps running because hw_vblank_wait() yields
         * one frame per iteration, but the menu state machine is parked
         * here until we return — no risk of $003C5A et al. double-handling
         * the arrows. */
        /* pc_set_start_level / pc_get_start_level / pc_level_split come from
         * pc.h (via pc_internal.h) — the single declaration point. */

        g_level_select_visible = 1;

        if (!hw_wait_resumed()) {
            g_state.picker_open = 0;
            memset(g_state.picker_held, 0, sizeof g_state.picker_held);
        }
        /* Wait for the entry fire press to release. */
        while (!g_state.picker_open && hw_get_fire()) {
            hw_vblank_wait();
        }
        g_state.picker_open = 1;

        /* World/level geometry comes from the SSoT accessors in pc.h
         * (pc_levels_in_world / pc_world_first_level) — never re-hardcode. */
        uint8_t *held = g_state.picker_held;
        int cancelled = 0;
        for (;;) {
            hw_vblank_wait();
            /* ESC closes the panel (hw_handle_key clears the flag); without
             * this check the picker loop kept spinning invisibly and the
             * menu appeared frozen. */
            if (!g_level_select_visible) {
                cancelled = 1;
                break;
            }
            int u = hw_joy_up(), d = hw_joy_down();
            int lt = hw_joy_left(), rt = hw_joy_right(), f = hw_get_fire();

            int level = pc_get_start_level();
            int world = 0, liw = 0;
            pc_level_split(level, &world, &liw);
            if (world < 0 || world >= pc_num_worlds_ui()) {
                world = 0;
            }
            int liw_max = pc_levels_in_world(world) - 1;
            if (liw < 0) {
                liw = 0;
            }
            if (liw > liw_max) {
                liw = liw_max;
            }

            /* UP/DOWN navigate level within current world (clamped, no wrap).
             * LOCKED targets refuse (pc_profile_try_select): the cursor can
             * only reach completed levels + the next one (or anything with
             * the unlock_all_levels knob on). */
            if (u && !held[0] && liw > 0) {
                pc_profile_try_select(pc_world_first_level(world) + (liw - 1));
            }
            if (d && !held[1] && liw < liw_max) {
                pc_profile_try_select(pc_world_first_level(world) + (liw + 1));
            }

            /* LEFT/RIGHT cycle worlds with wrap; reset to liw 0 of new world.
             * A world whose first level is locked can't be navigated to —
             * keep scanning in the pressed direction so unlocked worlds
             * remain reachable across a locked gap (wrap-around). */
            /* World cycling includes the Disk.4 extra worlds (slots 7+),
             * placed after world 6 in the wrap order — so LEFT from
             * UNDERWORLD (world 0) lands on the extras, per their billing
             * as the "before Underworld" bonus shelf. */
            int nw = pc_num_worlds_ui();
            if (lt && !held[2]) {
                for (int k = 1; k < nw; k++) {
                    if (pc_profile_try_select(pc_world_first_level((world + nw - k) % nw))) {
                        break;
                    }
                }
            }
            if (rt && !held[3]) {
                for (int k = 1; k < nw; k++) {
                    if (pc_profile_try_select(pc_world_first_level((world + k) % nw))) {
                        break;
                    }
                }
            }

            held[0] = (uint8_t)u;
            held[1] = (uint8_t)d;
            held[2] = (uint8_t)lt;
            held[3] = (uint8_t)rt;
            if (f) {
                break;
            }
        }
        g_level_select_visible = 0;
        /* The level shown, which after a fresh start nobody has set yet. */
        pc_set_start_level(pc_get_start_level());
        if (cancelled) { /* back to the menu, no level start.
                          * $39D0 is NOT a jsr'd function — it's
                          * a branch target inside the menu loop;
                          * its own no-action paths jump to $39BE
                          * (the loop continuation). A plain C
                          * return here unwinds the loop and ENDS
                          * the game thread (frame freezes with
                          * stale overlays). Jump like the engine
                          * does — cursor + highlight stay put. */
            rt_jump(ctx, ctx->image, TITLE_title_menu_time_check);
            return;
        }
        {
            g_pc_menu_visible = 0;
        }

        /* Same exit setup as the engine's PLAY GAME path
         * ($003AF4..$003B08). The INTREQ clear matters: stale title-bank
         * vector handlers ($003532 / $005694) fire post-overlay-load
         * otherwise and crash. */
        MW16(ctx->A[6] + 0x94u, 0x7FFFu);
        MW16(ctx->A[6] + 0x98u, 0x7FFFu);
        ctx->A[7] = 0x00080000u;
        ctx->D[0] = 0;
        rt_jump(ctx, ctx->image, LOADER_overlay_load);
        return;
    }
    if (cursor == 2u) {
        /* OPTIONS — same page ESC/Start opens from the title; the menu loop
         * keeps running underneath (proven by the ESC path, f948da7).
         * RESUME the loop with a plain return (the dispatch is a jsr from the
         * loop body) — re-entering $3872 resets the ENGINE cursor to 0 while
         * the on-screen highlight stays put, so fire would then run CONTINUE
         * with OPTIONS still visually selected (user-reported). */
        {
            pc_pause_open_options();
        }
        rt_jump(ctx, ctx->image, TITLE_title_menu_time_check);
        return;
    }
    /* cursor == 0 — CONTINUE — start the FIRST UNCLEARED level (profile.json
     * progress; level 1 on a fresh profile). Uses the same $150 hand-off as
     * the LEVEL SELECT picker (the engine's own PLAY GAME path $3AF4..$3B08
     * always starts level 1, so it is no longer delegated to). The first
     * uncleared level is always unlocked (everything before it is cleared),
     * so try_select cannot refuse; the level-1 fallback is belt-and-braces. */
    {
        {
            g_pc_menu_visible = 0;
        }
        int next = pc_menu_continue_level();
        if (!pc_profile_try_select(next)) {
            pc_set_start_level(1);
        }
        MW16(ctx->A[6] + 0x94u, 0x7FFFu);
        MW16(ctx->A[6] + 0x98u, 0x7FFFu);
        ctx->A[7] = 0x00080000u;
        ctx->D[0] = 0;
        rt_jump(ctx, ctx->image, LOADER_overlay_load);
    }
}

/* ── $003872 — title main-menu setup+loop. We OWN the option setup ───────────────
 * The menu draws three option records (PLAY GAME / ENTER PASSWORD / LOAD EXTRA
 * LEVELS) from the gp image at a5-relative addresses, via the glyph blitter
 * $0049B6. Rather than hooking the per-glyph drawer (a presentation hack), we
 * construct the option list ourselves: rewrite item 1's string ("ENTER PASSWORD"
 * at a5-$696) to "LEVEL SELECT" BEFORE the engine builds/draws the menu, so the
 * engine's own renderer draws our option. Selecting it (cursor 1) is handled by
 * native_main_menu_fire_dispatch ($0039D0) -> native level picker -> $150.
 *
 * The string lives in the loaded gp image; re-applying on every menu entry keeps
 * it correct across reloads (attract loop, LOAD-EXTRA return, exit-to-menu). */
/* First uncleared VANILLA level — what CONTINUE starts. */
int pc_menu_continue_level(void) {
    int next = 1;
    while (next < PC_NUM_LEVELS && pc_profile_completed(next)) {
        next++;
    }
    return next;
}

static void menu_write_string(uint32_t dst, const char *str) {
    uint32_t i = 0;
    for (; str[i]; i++) {
        g_mem[dst + i] = (uint8_t)str[i];
    }
    g_mem[dst + i] = 0;
}

/* The CONTINUE item's captured top-left, content px (set in native_menu_glyph_blit;
 * s_menu_page_base defined above it). The pc_menu_subtext_overlay small-text
 * subsystem anchors the CONTINUE target line + DISK.4 indicator off these (see
 * level_select_ui.c), so both sit relative to the real menu layout and fade with it. */
int g_pc_menu_visible = 0;  /* main menu on screen (subtext overlay gate) */
int g_menu_continue_x = -1; /* CONTINUE glyphs' top-left, content px (-1 = unknown) */
int g_menu_continue_y = -1;

void native_menu_setup(M68KCtx *ctx) {
    g_pc_menu_visible = 1;
    /* Item 0: "PLAY GAME" -> "CONTINUE". STRICT 10-char+NUL budget: the next
     * byte (a5-$699) is the high byte of item 1's page-dest pointer
     * ($04CE8A) — an 11-char string NUL's it and the LEVEL SELECT row gets
     * drawn into low RAM (burned 2026-06-11). The level it will start is shown by
     * the pc_menu_subtext_overlay small-text subsystem (src/port/level_select_ui.c). */
    menu_write_string(TITLE_title_text_play, "CONTINUE");

    menu_write_string(TITLE_title_text_password, "LEVEL SELECT"); /* <= "ENTER PASSWORD" */

    /* Item 2: "LOAD EXTRA LEVELS" -> "OPTIONS". Extra levels need no manual
     * load step anymore: Disk.4 is auto-detected and its worlds appear in
     * LEVEL SELECT; the freed row becomes the visible OPTIONS entry. */
    menu_write_string(TITLE_title_text_load, "OPTIONS");

    /* Engine extras flag (the old LOAD EXTRA LEVELS action) — set it
     * automatically whenever the disk provides extra worlds. */
    if (pc_extra_worlds_available() > 0) {
        MW8(0x38u, 0xFFu);
    }

    /* On-page indicators are drawn post-unpack by native_menu_art_unpack
     * ($3700 hook) — the engine renders the menu on page 1 only (GLYPH_LOG:
     * every item draw targets $4xxxx; page 2 is the pwfield restore source). */

    rt_continue_original(ctx, ctx->image);
}

/* $3700 — menu-art unpacker post-hook: page 1 ($49000) is unpacked from the
 * compressed art each menu entry, so on-page extras (the DISK.4 indicator)
 * must be re-drawn after every unpack. */
void native_menu_art_unpack(M68KCtx *ctx) {
    int is_menu_art = (ctx->A[0] == TITLE_title_menu_art);
    uint32_t dst = ctx->A[1];
    /* $3700 is entered with JSR from the title menu.  Stop the original body
     * at its caller's return PC; letting it run through the caller leaves the
     * guest frame on the wrong continuation and eventually trips the frame
     * watchdog during menu input. */
    rt_call(ctx, ctx->image, TITLE_title_menu_art_unpack);
    if (is_menu_art) {
        s_menu_page_base = dst; /* anchor base for the glyph-blit capture */
    }
}

void native_menu_cursor_down(M68KCtx *ctx) {
    /* $003C5A — direct port:
     *   move.w #$384, $2BE2(a5)
     *   cmpi.w #$2,   -$18BE(a5)
     *   beq.s  end
     *   addq.w #1,    -$18BE(a5)
     *
     * Confirmed working at main-menu (cop1lc=$008302). Cap = 2 because
     * the menu has 3 options: PLAY GAME / ENTER PASSWORD / LOAD EXTRA
     * LEVELS. The third is backed by Disk.4 and is conditional on the
     * disk being present (see [[project-disk4-extra-levels]]) — when
     * the row is hidden we still leave the engine's cursor cap at 2;
     * the UI just doesn't render row 3. */
    MW16(TITLE_title_menu_time, 0x0384);
    uint16_t cur = MR16(TITLE_title_menu_cursor);
    if (cur != 2) {
        MW16(TITLE_title_menu_cursor, cur + 1);
    }
}

void native_menu_cursor_up(M68KCtx *ctx) {
    /* $003C88 — symmetric: decrement cursor if > 0. */
    MW16(TITLE_title_menu_time, 0x0384);
    uint16_t cur = MR16(TITLE_title_menu_cursor);
    if (cur != 0) {
        MW16(TITLE_title_menu_cursor, cur - 1);
    }
}

/* ── $003C6E / $003C9A — main-menu LEFT/RIGHT: the DIFFICULTY selector ────────
 * Direct ports of the live disassembly (capstone over the loaded title
 * overlay; these two never original retail-image — they were stubbed to a no-op, which
 * is why left/right on PLAY GAME did nothing):
 *
 *   $003C6E (LEFT):  move.w #$384,$2BE2(a5)
 *                    tst.w  -$18BE(a5)   ; only on the PLAY GAME row
 *                    bne.s  end
 *                    btst   #0,$1F.w     ; already at the lowest setting?
 *                    bne.s  end
 *                    ror.w  $1E.w        ; rotate the difficulty bit right
 *
 *   $003C9A (RIGHT): same with btst #2 (highest) + rol.w $1E.w, then falls
 *                    through to $3CB2: `cmpi.w #1,-$18BE(a5)` → the password-
 *                    FIELD entry init (cursor into the text field). Cursor 1
 *                    is LEVEL SELECT in this port (no password field), so the
 *                    tail is intentionally NOT ported.
 *
 * Difficulty = the single set bit in the word at $1E (1=lowest, 2, 4=highest;
 * the menu loop's `and.w #7,$1E.w; lsl #2` indexes a per-difficulty record at
 * -$18C0(a5), so the row label/art follows automatically). */
void native_menu_diff_left(M68KCtx *ctx) {
    MW16(TITLE_title_menu_time, 0x0384);
    if (MR16(TITLE_title_menu_cursor) != 0) {
        return; /* not on PLAY GAME */
    }
    if (MR8(0x1Fu) & 0x01u) {
        return; /* lowest already   */
    }
    uint16_t v = MR16(RAM_game_mode);
    MW16(RAM_game_mode, (uint16_t)((v >> 1) | (v << 15))); /* ror.w #1 */
}

/* ── Vestigial password FIELD ("3MQLGPQLGP") beside LEVEL SELECT — RE'd ───────
 * Final RE (2026-06-11), correcting BOTH earlier theories. Live pcwatch on the
 * field region during a real menu entry shows three writers: $3700 (art unpack,
 * background), $49B6 (menu option strings) and **$3DAA — the field TEXT
 * renderer**. The "glyphs are baked into the artwork" claim (2026-06-10) was
 * FALSE: the text is created at runtime, cell by cell, by $3DAA:
 *
 *  - $3DAA (one cell at cursor offset -$15B6(a5)): phase 1 restores the cell
 *    background by copying page 2 → page 1 ($5CE99→$4CE99, 16 rows x 6 +$28
 *    steps); phase 2 reads the char from the live password buffer -$1380(a5),
 *    indexes the font at $1BB30 by (char-$20) and AND/OR-draws the glyph.
 *    The field init walks it across all 10 chars; the menu idle loop re-enters
 *    it every frame via `beq.w $3daa` in the original routine at $003BAA (a
 *    interpreter jump). The following inline bytes in that retail image are
 *    unreachable (no guest branch targets them).
 *  - Why every earlier entry override "didn't fire": the runtime adapter's override lookup
 *    SKIPS title-bank overrides at addresses >= $3294 while g_overlay_active,
 *    unless allow-listed (the menu allow-list). $3DAA/$3700 simply weren't on
 *    the list — nothing was inline. Both are allow-listed now.
 *
 * Ownership fix: native_menu_pwfield_draw overrides $3DAA and draws NOTHING —
 * passwords are replaced by LEVEL SELECT in this port, so the field has no
 * reason to exist. With the creator dead, the field area shows the art's own
 * clean background — VERIFIED (2026-06-11, override-only screenshots, normal +
 * highlighted cursor states): the art ships NO baked field text. The former
 * weave-copy erase machinery + the $3700 unpack wrapper were deleted. */
/* $3DAA — the password-field cell renderer (see the RE block above). The field
 * does not exist in this port; never draw it. */
void native_menu_pwfield_draw(M68KCtx *ctx) {
    /* Faithful state port of $3DAA minus the pixel writes. The routine is NOT
     * draw-only: besides rendering the cell it copies the current char from
     * the source walker *( -$13B4(a5) ) into the text shadow at
     * -$1380(a5) + -$15B6(a5) — and the PLAY GAME fire path DECODES that
     * shadow (password == start level/difficulty state), so a bare no-op
     * breaks game start (verified: rungame stuck in menu until this write
     * was restored). Registers need no mimicry: the original clobbers
     * d1/d2/d7/a0-a3 as scratch, so no caller may rely on them. */
    int16_t off = (int16_t)MR16(TITLE_title_password_position); /* -$15B6: char offset  */
    uint32_t src = MR32(MR32(TITLE_title_password_pointer));    /* *(-$13B4): char ptr  */
    MW8(TITLE_title_password_shadow + (uint32_t)(int32_t)off,   /* -$1380 text shadow   */
        MR8(src));
    /* The guest reaches $3DAA with JSR from the menu loop.  This replacement
     * owns the draw body, so finish through the guest return address instead
     * of leaving the executor at the override identity forever. */
    (void)rt_return_from_native(ctx);
}

void native_menu_diff_right(M68KCtx *ctx) {
    MW16(TITLE_title_menu_time, 0x0384);
    if (MR16(TITLE_title_menu_cursor) != 0) {
        return; /* not on PLAY GAME */
    }
    if (MR8(0x1Fu) & 0x04u) {
        return; /* highest already  */
    }
    uint16_t v = MR16(RAM_game_mode);
    MW16(RAM_game_mode, (uint16_t)((v << 1) | (v >> 15))); /* rol.w #1 */
}

void native_overlay_loader_reloc(M68KCtx *ctx) {

    if (ctx->D[0] == 3u) {
        /* d0=3: END-GAME / credits overlay. Path taken by $5773A2 (the win-
         * sequence tail: marry-man-repairs-machine → teleport → cutscene).
         * Decoded from the chunk descriptor table at relocated $8D6 (source
         * $6DEBA): group d0=3 has ONE entry — Disk.3 off $0C7100, len $1888C,
         * decrunch to $3330 — followed by a callback `$00000100` meaning
         * "after load, jmp via mem[$100]" (which is the dest just pushed:
         * $3330). So effectively: load disk3 → decrunch at $3330 → jmp $3330. */
        overlay_load_credits(); /* shared pure loader (see overlay_load.c) */
        rt_activate_image(ctx, BENEFACTOR_IMAGE_CREDITS);
        pc_register_wait_idioms(BENEFACTOR_IMAGE_MASK_CREDITS, 0u, (uint32_t)RT_MEM_SIZE);
        /* Flip dispatch to the credits/end-game bank — different bytes at
         * $3330+ than gameplay, so the gpl table mustn't match here. */
        g_pc_screen = PC_SCR_CREDITS;
        benefactor_log_write(BENEFACTOR_LOG_DEBUG, "override",
                             "[overlay-loader] $150 d0=3: end-game/credits overlay loaded;"
                             " entering $3330 with credits bank active\n");
        rt_jump(ctx, ctx->image, TITLE_title_start);
        return;
    }
    if (ctx->D[0] == 2u) {
        /* d0=2: back to the title, from the end of the credits. The title is
         * started afresh by the main thread, which ends this one at its wait. */
        pc_request_title();
        for (;;) {
            hw_vblank_wait();
        }
    }
    if (ctx->D[0] != 0) {
        benefactor_log_write(BENEFACTOR_LOG_WARNING, "override",
                             "[overlay-loader] $150 d0=%u unhandled", (unsigned)ctx->D[0]);
        rt_exit_to_host(ctx);
        return;
    }
    /* This is the real menu→"Start Game" hand-off: load the gameplay overlay
     * (3 disk chunks + ATN! decrunch + two-pass relocation) and enter $577000.
     * Sets g_enter_gameplay so pc_step_coro restarts the coroutine on the
     * gameplay bank through the image-qualified executor boundary. */
    native_overlay_load_d0();

    /* The real $150 routine (replaced by this override) also initialises the
     * low-memory display sentinels and gameplay mode word it depends on. Without
     * the $3e/$184 sentinels the card glyph renderer scribbles the disk-chunk
     * pointer table at $100; without a valid $1e.w the $577000 prologue and
     * $57DEAC read the attract/game-over marker and pull garbage joystick input.
     * The attract hand-off reaches this same path, so normalise here. */
    gameplay_handoff_prepare_low_memory();

    /* Preload all 60 level names natively, BEFORE the game ever runs.
     *
     * The boot-time gameplay overlay loaded at $577000 includes a per-world
     * disk-load descriptor table at $577452. Each world is a zero-terminated
     * list of chunks; each chunk = 3 longwords (dest_metadata, src_encoded,
     * length). For each world, the LAST chunk is the one containing the
     * level descriptor + 10-entry name table at byte offset $61.
     *
     * src_encoded layout: (disk_offset << 8) | (disk_index_zero_based).
     *
     * We read each world's last chunk into a scratch g_mem area, run the
     * existing atn_decrunch on it, then scrape the names — no engine state
     * touched, no levels played. See [[project-title-card-structure]] for
     * the renderer-buffer copy code at $57CBBA (g_mem-resident at runtime). */
    {
        pc_preload_all_level_names();
    }

    /* Level-select hand-off: the gameplay dispatcher at $5779AA reads $20.w
     * (subtract 1, *4, indexes the 60-entry level table at $57782E). The
     * title's password-screen code at $003A40 clamps $20.w to 1..$3c every
     * frame it runs, so any pre-fire poke gets reverted. We're past the
     * title now (it just jmp'd to $150), so this is the right moment to
     * apply the user's selection from pc_set_start_level(). g_pc_start_level
     * is 0 when no override was set — leave $20.w alone in that case so the
     * normal title-driven value (level 1 at fresh boot) stands. */
    if (g_pc_start_level > 0) {
        int n = g_pc_start_level;
        g_mem[RAM_level] = 0;
        g_mem[RAM_level + 1] = (uint8_t)n;
        benefactor_log_write(BENEFACTOR_LOG_DEBUG, "override",
                             "[level-select] applying $20.w = %d at $150 hand-off\n", n);
    }
    g_gameplay_entry = GAMEPLAY_game_start;
    g_enter_gameplay = 1;
    benefactor_log_write(BENEFACTOR_LOG_DEBUG, "override",
                         "[overlay-loader] $150 d0=0: gameplay overlay loaded; entering $577000");
    /* The title branched here (no return address) and is finished: the host
     * restarts the game thread on the gameplay image. Unwind this run
     * deliberately rather than leaving the boundary unspoken. */
    rt_exit_to_host(ctx);
}

void boot_state_parts(void) {
    STATE_PART(s_menu_page_base);
    STATE_PART(g_pc_menu_visible);
    STATE_PART(g_menu_continue_x);
    STATE_PART(g_menu_continue_y);
    STATE_PART(g_level_select_visible);
}
