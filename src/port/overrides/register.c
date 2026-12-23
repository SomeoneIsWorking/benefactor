/* register.c — Native override registration hub
 *
 * Implementations live in domain-specific files:
 *   hw.c     — hardware-wait eliminators, blitter init
 *   boot.c   — boot animation
 *   copper.c — copper list rebuild helpers, frame-level overrides
 *   render.c — render pipeline hook wrappers
 */
#include "port/config.h"
#include "port/port_internal.h"

#include "gameplay_symbols.h"
#include "loader_symbols.h"
#include "main_symbols.h"
#include "title_symbols.h"

/* ── Registration ────────────────────────────────────────────────────────────
 * Called once from pc_init_state().  Maps M68K addresses to native C
 * implementations.  Address order matches the game call sequence. */
void pc_register_overrides(void) {
    {
        pc_config_load();
    } /* benefactor.json */

    /* Diagnostic: executing the exception vector table is always a wild jump. */
    {
        rt_register_native(BENEFACTOR_IMAGE_MASK_ALL, 0x000000u, pc_trap_vector_execution);
    }

    /* Hardware waits (overrides/hw.c) */
    /* NOTE: $0030C2 is NOT a hardware-wait loop — it is the state-machine
     * dispatch RE-ENTRY (movem.l (a7)+,a4-a6; bra $3092). Overriding it with a
     * no-op swallowed every screen transition, so the disk-boot flow unwound
     * after the intro instead of advancing. Let the original retail-image
     * original dispatch re-entry run. */
    rt_register_replacement(MAIN_blitter_wait_clear, native_blitter_wait_clear);

    /* The poster's vertical-blank poll ($003390, overrides/hw.c): the host owns
     * the frame wait, so the guest's two beam polls do not have to be spun. */
    rt_register_override_title(TITLE_title_poster_vblank_poll, native_poster_vblank_poll);

    /* Boot animation (overrides/boot.c) */
    rt_register_replacement(MAIN_boot_animation, native_boot_anim_iterator);

    /* Runtime disk-overlay loader → loads the gameplay bank and enters it.
     * $6D714 is the original entry; the game relocates the body to $150 and the
     * title IRQ calls it there to start the game (the path that actually fires). */
    rt_register_override(MAIN_overlay_load_start, native_overlay_loader);
    rt_register_override(LOADER_overlay_load, native_overlay_loader_reloc);
    /* The last level's win ($5773B0) and the credits' end call it too. */
    rt_register_override_gp(LOADER_overlay_load, native_overlay_loader_reloc);
    /* Native port of the title-bank glyph blitter ($0049B6) — the engine's
     * menu-text drawer. Lets us render "LEVEL SELECT" when asked to draw
     * "ENTER PASSWORD" without touching the chip-RAM strings. See
     * native_menu_glyph_blit() for the full disassembly translation. */
    {
        rt_register_replacement_title(TITLE_title_draw_text, native_menu_glyph_blit);
    }

    /* We OWN the title menu's option setup: native_menu_setup ($003872) rewrites
     * item 1 to "LEVEL SELECT" before the engine builds/draws the menu, and the
     * fire-dispatch ($0039D0) routes cursor 1 to the native level picker (then
     * $150) instead of the password screen. cursor 0 (PLAY GAME) and the per-
     * frame drawing/animation still run through original address $003872. The
     * leaf helpers (glyph blit $0049B6, cursor $3C5A/$3C88) stay overridden above. */
    {
        rt_register_override_title(TITLE_title_menu_setup, native_menu_setup);
        rt_register_override_title(TITLE_title_menu_fire, native_main_menu_fire_dispatch);
    }

    /* $003C5A / $003C6E / $003C88 / $003C9A — four arrow-direction handlers
     * in the title menu. Each is a short rts-terminated mini-routine
     * starting with `move.w #$384,$2BE2(a5)` (audio re-trig?) and updating
     * the menu cursor at $E742(a5). Reconstructed from the chip-dump bytes:
     *
     *   $003C5A (DOWN): move.w #$384,$2BE2(a5)
     *                   cmpi.w #$2,$E742(a5)
     *                   beq.s  end   ; if cursor already 2, do nothing
     *                   addq.w #1,$E742(a5)
     *
     *   $003C88 (UP):   move.w #$384,$2BE2(a5)
     *                   tst.w  $E742(a5)
     *                   beq.s  end   ; if cursor 0, do nothing
     *                   subq.w #1,$E742(a5)
     *
     *   $003C6E / $003C9A handle LEFT/RIGHT — the DIFFICULTY selector on the
     *   PLAY GAME row (rotate the bit in $1E.w, clamped by $1F bits 0/2).
     *   They were redirected to $003872 for a long time, which is why
     *   left/right appeared dead — now direct C ports (native_menu_diff_*).
     *
     * These focused native owners preserve the measured menu behavior. */
    {
        rt_register_replacement_title(TITLE_title_menu_down, native_menu_cursor_down);
        rt_register_replacement_title(TITLE_title_menu_up, native_menu_cursor_up);
        rt_register_replacement_title(TITLE_title_difficulty_left, native_menu_diff_left);
        rt_register_replacement_title(TITLE_title_difficulty_right, native_menu_diff_right);
    }
    /* $003700 — menu-art unpacker post-hook: re-draws on-page extras (the
     * DISK.4 indicator) after each page-1 unpack. */
    {
        rt_register_override_title(TITLE_title_menu_art_unpack, native_menu_art_unpack);
    }
    /* $003DAA — the password-field text renderer (cell-wise, from the live
     * password buffer). We OWN it and draw nothing: the field is replaced by
     * LEVEL SELECT in this port. See the RE block in boot.c. (The art itself
     * ships a clean field area — verified.) */
    {
        rt_register_override_title(TITLE_title_password_draw, native_menu_pwfield_draw);
    }
    /* Gameplay overlay's disk reader ($577B8C) — services the "ACCESSING!"
     * level load natively (gp-only: doesn't affect the title/intro). */
    rt_register_override_gp(GAMEPLAY_disk_read, native_gp_disk_read);
    /* In-game level-segment decruncher ($577E96): adds IMP! (fan Disk.4)
     * support next to the original retail-image ATN! path. */
    {
        rt_register_override_gp(GAMEPLAY_level_decrunch, native_level_decrunch);
    }

    /* Copper / frame (overrides/copper.c) */
    rt_register_override(MAIN_copper_blit_setup, native_sprite_blitter_setup);

    /* Render pipeline (overrides/render.c) */
    /* Replacement: it reimplements $0052A4 outright (it only ever calls the
     * different routine $0052F0), so the adapter must complete the RTS. */
    rt_register_replacement(MAIN_after_blit, native_post_blit_handler);

    /* Gameplay flow (overrides/gameplay.c) — native maps of game-flow
     * decisions. $578C3E is the end-of-level trigger (game-over vs next level). */
    rt_register_override_gp(GAMEPLAY_level_ended, native_end_of_level);
    level_complete_register();
    invincible_register();
    boot_state_parts();
    player_command_state_parts();
    gameplay_state_parts();
    rope_state_parts();
    level_complete_state_parts();
    pickup_state_parts();
    platformer_state_parts();
    hw_beam_state_parts();
    hw_audio_state_parts();
    /* $59C5B0 = the card/menu screen renderer, reached by branch (bra.w) inside
     * the music interrupt handler $59BA7A rather than by JSR. It bypasses the
     * CONTINUE/GAME OVER screen: once the menu phase begins (bit6+bit5 of
     * $1093) the current level is reloaded instead, so death goes straight back
     * to the level card. Its pass-through is rt_continue_original, not rt_call —
     * see native_gameover_menu and docs/issues/0013. */
    rt_register_override_gp(GAMEPLAY_game_over_menu, native_gameover_menu);
    rt_register_override_gp(GAMEPLAY_level_stream, native_level_load);
    {
        rt_register_override_gp(GAMEPLAY_player_drop_item, native_place_probe);
    }

    /* Widescreen object capture (overrides/gameplay.c): record each object's
     * UNCLIPPED draw params at the engine's per-object draw choke point ($57D8D0,
     * before its 352px camera-clip) so the native renderer can draw objects across
     * the full wide view. Both call the original guest body → vanilla unaffected. */
    rt_register_override_gp(GAMEPLAY_objects_update, native_objwalk);
    /* Per-object loop step ($57D7BC): re-implements one walker iteration with a WIDENED
     * camera cull so $06xxxx objects (torches/teleporter/enemies) in the wide margins
     * still dispatch and reach the $57D8D0 capture (issue #4). margin==0 (default 352)
     * keeps the original $30/$170 window → vanilla unchanged. */
    rt_register_override_gp(GAMEPLAY_objects_next, native_objstep);
    /* Animated-object cull ($57D8B4): the walker routes objects with a non-zero anim
     * nibble to a SEPARATE camera window ($30/$1b0) — this is where $06xxxx torches/
     * teleporter/enemies were culled (static $05xxxx decorations use the $57D7BC path).
     * Widen it the same way. */
    rt_register_override_gp(GAMEPLAY_objects_next_animated, native_objstep_b);
    rt_register_override_gp(GAMEPLAY_object_draw, native_objdraw_capture);
    /* The player is drawn by its own routine ($57A666), not the object loop. */
    rt_register_override_gp(GAMEPLAY_player_draw, native_player_capture);
    /* Cookie-cut characters (walkers/enemies) build blit descriptors at $57D3F4
     * (executor $57D6C4) — a separate path from the $57D8D0 object loop. Capture
     * each at entry (D0/D1/D5/A1) before its camera-clip; super-call the body. */
    rt_register_override_gp(GAMEPLAY_character_draw, native_char_capture);
    /* Object anim+draw dispatcher ($59AC38): own its init-integrity gate so a corrupt
     * low-RAM state ($1890 != $0200, e.g. a stale savestate) yields a clear diagnostic
     * in our code instead of the engine's bail wild-jumping into object data (the W6L2
     * "no function at $58081A" crash). Good state delegates to the original guest body. */
    {
        rt_register_override_gp(GAMEPLAY_object_animate, native_obj_anim_59AC38);
    }
    /* Marry-Man build-entry capture: $57B07C (compositor frame start → clear), $57B19E
     * (RED build) and $57B856 (BLIND build) — fire per-record before the cull, so EVERY
     * marry man (in view + culled) is captured with the engine's own frame/facing/variant,
     * resolved natively from the $4a72 table. See overrides/gameplay.c. */
    {
        rt_register_override_gp(GAMEPLAY_merry_men_update, native_build_clear);
        rt_register_override_gp(GAMEPLAY_merry_man_build, native_build_red);
        rt_register_override_gp(GAMEPLAY_merry_man_build_blind, native_build_blind);
    }
    /* Static-placement OBJECTS (caged Marry Men + level sprites) are drawn by walking
     * the object-only queue $5A39EC in native_wsstatic_compose (native_renderer.c) — no
     * override needed (the $57B0EE builder hook was double-emitted/unreliable, removed). */
    /* ROPES (blitter LINE-mode, $57DD42): capture every rope segment's UNCLIPPED world
     * endpoints at the SHARED clip/emit entry $57DCD4 (= a5-$113e — every rope creator
     * jmps there via rt_jump, BEFORE the vanilla-window clip/cull), reset at the build
     * driver $57DCAE. native_wsrope_compose (native_renderer.c) draws from the capture, so
     * ropes show across the full wide view (incl. creators culled off the vanilla view).
     * Both call the original guest body → vanilla unaffected. */
    {
        rt_register_override_gp(GAMEPLAY_ropes_build, native_wsrope_build);
        rt_register_override_gp(GAMEPLAY_rope_segment, native_wsrope_seg);
    }
    /* ANIMATED PAGE PATCHES (water surface line): the walker's multi-tile path $57D81C
     * CPU-writes 16x2 5-plane patches straight into the page (no blit) and culls to the
     * vanilla window — BenRen missed them entirely. Capture each record PRE-cull; the
     * original guest body still runs (engine behaviour identical). native_wswater_compose draws. */
    {
        rt_register_override_gp(GAMEPLAY_objects_page_patch, native_anim_patch);
    }
    /* GET READY / GAME OVER banner: the native wide renderer ignores the engine page,
     * so the banner (drawn there) was invisible. Capture each of its three elements so
     * the renderer can composite them as a centered top UI overlay: the box ($578974),
     * the teleport animation ($578B94), and the text ($578860 GET READY / $57889C GAME
     * OVER, rendered by the $57892E font). */
    {
        rt_register_override_gp(GAMEPLAY_banner_box, native_banner_capture);
        rt_register_override_gp(GAMEPLAY_banner_teleport, native_telanim_capture);
        rt_register_override_gp(GAMEPLAY_banner_get_ready, native_getready_capture);
        rt_register_override_gp(GAMEPLAY_banner_game_over, native_gameover_text_capture);
        /* LEVEL COMPLETE banner: capture its text like the siblings + replace the
         * vanilla "PASSWORD: ..." with "LEVEL COMPLETE" after each build. */
        {
            rt_register_override_gp(GAMEPLAY_banner_level_complete,
                                    native_levelcomplete_text_capture);
            rt_register_override_gp(GAMEPLAY_password_build, native_password_build);
        }
    }

    /* BENMOTION platformer physics (opt-in "platformer_physics", overrides/
     * platformer.c): native flight owns rise ($579D84) + fall ($579F3A), the
     * engine's own hop and long-jump commits start it, and the bind_hop trigger
     * rides the per-frame terrain pass. Knob off = verified passthrough. */
    {
        rt_register_replacement_gp(GAMEPLAY_player_state_hop, native_pf_hop);
        platformer_register_cut_arcs();
        {
            rt_register_replacement_gp(GAMEPLAY_player_state_long_jump, native_pf_lj);
        } /* the LONG JUMP */
        rt_register_replacement_gp(GAMEPLAY_player_state_bounce, native_pf_longjump);
        rt_register_replacement_gp(GAMEPLAY_player_state_fall, native_pf_fall);
        {
            rt_register_replacement_gp(GAMEPLAY_player_state_diagonal_hop, native_pf_diag);
        } /* UP+dir diagonal hop */
        {
            /* fall-damage scaling knob ("fall_damage"), independent of platformer */
            rt_register_replacement_gp(GAMEPLAY_player_state_landing, native_pf_landing_impact);
        }
        rt_register_replacement_gp(GAMEPLAY_player_terrain, native_pf_collision);
    }

    /* Native gameplay SFX trigger. There is no alternate static implementation. */
    rt_register_replacement_gp(GAMEPLAY_sound_start, native_sfx_trigger);

    /* ── Modern controls (OPT-IN: "modern_controls", default false) ──────────────
     * The modern scheme separates INTERACT from FIRE: X (interact) collects items,
     * toggles levers, and — with Down — drops the carried item; Hop is its own
     * bindable action; FIRE no longer interacts. It also widens the pickup/interact
     * reach (vanilla's window is tiny and one-sided). All of it is implemented by
     * three overrides — the input re-gate ($57DEAC, overrides/gameplay.c) and the
     * pickup/lever wideners (overrides/pickup.c).
     *
     * When modern_controls is OFF (default), NONE of these are registered, so the
     * engine's ORIGINAL handlers run: Fire does pickup/interact/drop-with-Down and
     * Up is jump — i.e. exactly the authentic Amiga control scheme.
     *
     * KNOWN GAP (TODO): a few interactions are NOT yet on the interact key in modern
     * mode and still respond to FIRE — notably PICKING UP / CARRYING MERRY MEN (you
     * lift and toss them to spots they can't reach on their own, and move the gray
     * "blind"/unconverted ones away from hazards). Their pick-up handlers aren't in
     * the pickup/interact override lists (overrides/pickup.c) yet; find them
     * (PICKUP_SCAN / object-table walk) and add them so modern mode covers them.
     *
     * Two INDEPENDENT user knobs (resolved via the unified config, ENV > REPL > JSON):
     *   - "modern_controls" (bool): X=interact trigger, X+Down drop, Hop; gates ONLY the
     *     input-remap override below.
     *   - "interact_extend" (px): extra horizontal pickup/interact reach; works in BOTH
     *     schemes and is DECOUPLED from modern_controls. The pickup/interact wideners are
     *     registered unconditionally (with extend==0 they are a verified pure passthrough)
     *     and extend is resolved LIVE per frame, so a runtime `cfg interact_extend N`
     *     widens the reach with no restart. Debug-only env: PICKUP_SCAN identifies
     *     item handlers. */
    {

        benefactor_log_write(
            BENEFACTOR_LOG_DEBUG, "override",
            "[controls] modern_keyboard=%d modern_controller=%d interact_extend=%d\n",
            pc_modern_kb(), pc_modern_pad(), interact_extend_px());

        if (pc_cfg_bool("pickup_scan", 0)) {
            pickup_register_scan(); /* diagnostic — identify item handlers */
        } else {
            /* Registered unconditionally: the per-device modern flags are resolved
             * LIVE inside the overrides (options-menu toggles need no restart) and
             * with both flags off every one of these is a verified passthrough. */
            player_command_register();
            pickup_register();
            interact_register();
        }
    }
}
