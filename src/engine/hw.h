/*
 * hw.h  –  PC hardware abstraction for the guest game
 *
 * Replaces Amiga OCS/CIA register accesses with SDL3 equivalents:
 *
 *   Custom chip writes → SDL3 display / audio commands
 *   Custom chip reads  → synthetic beam counter, etc.
 *   CIA registers      → SDL3 timer, keyboard input
 *   Disk Load calls    → direct fread from WHDLoad disk images
 */
#pragma once
#include <SDL3/SDL.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

/* ── Memory-mapped I/O (called from the runtime adapter) ──────────────────── */

uint8_t hw_read8(uint32_t addr);
uint16_t hw_read16(uint32_t addr);
uint32_t hw_read32(uint32_t addr);
void hw_write8(uint32_t addr, uint8_t v);
void hw_write16(uint32_t addr, uint16_t v);
void hw_write32(uint32_t addr, uint32_t v);

/* ── Lifecycle ─────────────────────────────────────────────────────────────── */

int hw_init(const char *title, const char **disk_paths, int n_disks);
void hw_request_headless(void); /* call before hw_init: render fb but open no window */
void hw_fini(void);

/* Report everything the guest was doing, using only async-signal-safe calls.
 * `why` names the occasion. Used by the frame watchdog and by the crash
 * reporter — see port/crash_report.h. */
void hw_report_guest_state(const char *why);

/* Frame watchdog: arm before a single-frame step; if the guest runs far more than
 * a frame needs without finishing it, or `seconds` pass with no end to it, the
 * report names the likely cause (last hw register read + cop1lc) and the app is
 * killed. Disarm after the frame returns.
 *
 * `what` is the report's first line, and a watchdog trip is written by the same
 * signal-safe writer as a fault, so make it a sentence that says a frame hung.
 * A bare tag there is indistinguishable from a crash in the log. */
void hw_watchdog_arm(const char *what, int seconds);
void hw_watchdog_disarm(void);
void hw_watchdog_rearm(void);

/* Current INTENA interrupt-enable shadow ($DFF09A). */
uint16_t hw_get_intena(void);

/* ── Vsync / frame pacing ──────────────────────────────────────────────────── */

/*
 * Call once per game frame.  Pumps SDL events, presents the rendered
 * framebuffer, and sleeps until the next 50 Hz tick.
 * Returns 0 to keep running, 1 if the user closed the window.
 */
int hw_present_frame(void);
/* Present one frame while the game is frozen (pause menu / freecam). Unlike
 * hw_present_frame it does not decline on the beam — a parked guest does not
 * move the beam — so the 50 Hz pacing at the end of a present still runs. */
int hw_present_paused_frame(void);

/* For a host that asks for each picture (a page's animation frame) and must never
 * be made to wait. Once it follows the host's flips, a frame step only produces
 * its tick: run one for as long as the picture needs it, then show the picture. */
void hw_follow_host_flips(void);
int hw_host_flip_needs_tick(uint64_t flip_ns);
void hw_show_host_flip(uint64_t flip_ns);

/* Get pointer to the internal ARGB8888 framebuffer (HW_DISPLAY_W × HW_DISPLAY_H pixels). */
const uint32_t *hw_get_framebuffer(void);

/* There is no "the frame number" here any more. The display path counts the
 * frames it SHOWED and the frames the guest PRODUCED separately, and a caller
 * says which one it means: pc_presented_frame_num() / pc_game_frame_num() in
 * port/frame_accounting.h. Beam-frame boundaries are g_hw_beam_crossed below. */

/* Render nsamples of stereo (interleaved L,R) PCM at 22050 Hz from the current
 * audio channel state. For offline capture/comparison (e.g. the harness). */
void hw_audio_render(short *buf, int nsamples);
/* Push nframes stereo samples to the audio device (queue/push output mode). */
void hw_audio_queue(const short *buf, int nframes);

/* Native SFX voice (ch 0/1): play a whole sample in one shot from the descriptor,
 * bypassing the per-frame chunk-follow that truncated/quieted SFX. See hw_audio.c. */
void hw_audio_sfx_play(int ch, uint32_t ptr, int len_bytes, int period, uint8_t vol,
                       uint32_t loop_ptr, int loop_len);
void hw_audio_sfx_stop(int ch);

/* Get/set current input state (shared between harness and hw.c). */
int hw_get_fire(void);
int hw_get_mouse_lmb(void);
int hw_get_interact(void); /* dedicated interact key (X/LShift), not fire */
void hw_set_interact(int on);
int hw_get_drop(void); /* dedicated DROP button — one of the drop bindings */
void hw_set_drop(int on);
int hw_get_hop(void); /* HOP action — separate from the Up direction */
void hw_set_hop(int on);
void hw_set_fire(int on);
void hw_set_mouse_lmb(int on);
void hw_set_no_pace(int on);
void hw_set_external_input(int on);
void hw_set_joystick(int up, int down, int left, int right, int fire);
int hw_joy_up(void);
int hw_joy_down(void);
int hw_joy_left(void);
int hw_joy_right(void);
/* Single shared keyboard→input mapper (SDL keysym). Used by both the standalone
 * and the harness so there is one input path. */
void hw_handle_key(int sym, int down);
/* Navigation intents a non-key device can deliver to a key-driven overlay.
 * Named constants rather than an enum: this header is C11 and shared with C++
 * callers, and an enum here would be sized as an int (measured: clang-tidy
 * performance-enum-size, which the project treats as an error). */
#define HW_NAV_UP 0
#define HW_NAV_DOWN 1
#define HW_NAV_LEFT 2
#define HW_NAV_RIGHT 3
#define HW_NAV_SELECT 4
#define HW_NAV_CANCEL 5
/* The pause menu reads navigation through pc_pause_input_* instead of the
 * gameplay action state, so a controller or a touch press has to be delivered
 * as the same intent the keyboard sends. One statement of that mapping serves
 * both device owners. 1 = an active overlay consumed the event. */
int hw_overlay_navigate(int intent, int down);
/* Called after Lucent-routed Android touch changes logical action state. */
void hw_touch_controls_changed(void);
/* Fire held on a device whose controls are VANILLA (not modern) — that fire
 * keeps its original interact/drop meaning in the pickup/input overrides. */
int hw_get_fire_vanilla(void);
void hw_set_fire_vanilla(int on); /* harness forced fire = vanilla semantics */
/* Shared handler for controller (hot-plug/buttons/axes) + window SDL events;
 * called from both event pumps (standalone + harness). 1 = consumed. */
int hw_handle_sdl_event(const union SDL_Event *ev);
int hw_pad_count(void); /* connected game controllers */
/* Re-resolve "widescreen_mode" (disabled|16:9|ultrawide|auto) and apply the
 * output width live (options menu / window resize). */
void hw_widescreen_refresh(void);
/* Re-read the "game_speed" cfg knob (normal=100% | turbo=120%); the options
 * menu calls this after persisting a change. hw_set_ffwd is the hold-to-fast-
 * forward (500%) action, driven from the PI_FFWD binding. */
void hw_speed_refresh(void);
void hw_set_ffwd(int held);
/* 1 when a wall-clock 20ms music/audio frame is due. Always 1 at 100% speed
 * (per-game-frame, the deterministic harness path); at faster speeds music
 * ticks + PCM render are held to real time so audio doesn't speed up. */
int hw_audio_frame_due(void);

/* Frame-time profiler (F3 overlay): EMA (1/32) microseconds per section +
 * once-per-second fps. pc_step times the game step; hw_present_frame times
 * render/compose/present. */
typedef struct {
    uint32_t game_us, render_us, compose_us, present_us;
    int fps;
} HwPerf;
extern HwPerf g_hw_perf;
extern int g_hw_perf_overlay;
uint64_t hw_perf_now_us(void);
void hw_perf_acc(uint32_t *ema_us, uint64_t t0_us);

/* ── Disk load (replaces ILLEGAL intercept) ────────────────────────────────── */

/*
 * Load `len` bytes from disk `disk` (1-based) at byte offset `offset`
 * into g_mem at Amiga address `dst`.
 */
int hw_load_disk(int disk, uint32_t offset, uint32_t len, uint32_t dst_amiga);

/* ── Framebuffer: written by the copper/display logic ─────────────────────── */

/* Width and height match PAL OCS display window */
/* Native display width. The Amiga playfield is ~320 lores px, but title/credits
 * panels and the in-game HUD extend into horizontal overscan; render ~10% wider
 * (352) so they aren't clipped. The renderer fills any area beyond the active
 * playfield with border colour, so widening never corrupts a screen. */
#define HW_DISPLAY_W 352
#define HW_DISPLAY_H 282

/* Widescreen output: the engine renders the 4:3 playfield into s_fb at
 * HW_DISPLAY_W; the OUTPUT surface may be wider (HW_OUT_MAX cap). The 352-wide
 * content is composited centered into the output, the L/R margins start as black
 * pillarbox (Phase 2) and later carry native-rendered world (Phase 3+). The
 * harness/comparison path keeps using the 352-wide s_fb directly. */
#define HW_OUT_MAX 960
int hw_output_width(void);                       /* current output width (>=HW_DISPLAY_W) */
const uint32_t *hw_get_output_framebuffer(void); /* wide composited surface (HW_OUT × H) */

/*
 * Called by the copper emulation (or replaced copper logic) to set one
 * pixel in the output framebuffer (ARGB8888).
 */
void hw_set_pixel(int x, int y, uint32_t argb);

/* Palette: 32 entries × 12-bit Amiga colour → ARGB32 */
void hw_set_color(int idx, uint16_t amiga_rgb12);

/* Set a frame limit for auto-exit (0 = unlimited).  Useful for testing. */
void hw_set_frame_limit(int frames);

/* Global run flag – set to 0 to request graceful exit */
extern int hw_running;

/* ── Input ─────────────────────────────────────────────────────────────────── */

/* Returns JOY0DAT-style value: bits [1]=up,[3]=down,[9]=left,[11]=right,[8]=fire */
uint16_t hw_joystick(void);

/* CIA-A keyboard byte (parallel data register) – 0xFF if no key */
uint8_t hw_cia_keyboard(void);

/* ── Guest-runtime helpers ───────────────────────────────────────────────────── */

/* Return BZERO state: 1 = blit complete, 0 = blitter busy */
int hw_blitter_bzero(void);

/* Block until blitter BZERO becomes 1 (blit complete) */
void hw_blitter_sync(void);

/* Charge a native vblank wait to guest time and yield the game flow. */
void hw_vblank_wait(void);
/* The two halves of that wait, for guest code that polls VPOSR bit 8 itself:
 * _below waits for the beam to come down past line 256, _above for it to wrap
 * back. See src/port/wait_idiom.h for why this port recognises those loops. */
/* As the game thread is started: 1 on a restored state. hw_wait_resumed is 1
 * until the re-entered wait returns, for a native body that waits in a loop. */
void hw_resume_past_wait(int resumed);
int hw_wait_resumed(void);
void hw_beam_state_parts(void);
void hw_audio_state_parts(void);
void hw_beam_wait_below(void);
void hw_beam_wait_above(void);
void hw_beam_wait_scanline(uint8_t line);
/* Mark the next gameplay coroutine's first main-loop scanline poll as the
 * display-frame handoff after its transition card. */
void hw_begin_gameplay_frame_sequence(void);

/* Beam-boundary accounting: frames the guest's cycle-derived beam crossed, how
 * many were presented, and how many were declined because the caller was not
 * the parkable game flow. Surfaced by /state and the frame watchdog. */
extern volatile uint32_t g_hw_beam_crossed;
extern volatile uint32_t g_hw_beam_taken;
extern volatile uint32_t g_hw_beam_declined;
extern volatile uint32_t g_hw_beam_declined_off_flow;
/* Last BLTxxx register written before BLTSIZE, for diagnostics. */
extern volatile uint32_t g_hw_beam_by_flow;
extern volatile uint32_t g_hw_beam_by_irq;
extern volatile uint32_t g_hw_beam_by_host;
/* HW_BLT_REGS words cover the shared blitter set $040..$074; an interrupt
 * delivered mid-sequence saves and restores them (docs/issues/0007). */
#define HW_BLT_REGS 27
int hw_blit_setup_open(void);
void hw_blit_regs_save(uint16_t *dst);
void hw_blit_regs_restore(const uint16_t *src);
extern volatile uint32_t g_hw_blt_last_reg;
extern volatile uint32_t g_hw_present_calls;
extern volatile uint32_t g_hw_present_reentrant;

/* Yield-per-frame fire-wait — replaces the folded `tst.b $bfe001; b(mi|pl) self`
 * busy-loop. want_pressed=1: block until fire is pressed; =0: until released. */
void hw_wait_fire(int want_pressed);

/* ── Harness hooks (used only by the separate oracle harness) ───────────── */

/* Set this to a callback that fires at the end of every hw_present_frame().
 * NULL (default) = disabled.  Used by the comparison harness. */
extern void (*g_harness_frame_hook)(void);

/* Set this to a callback that fires immediately before hw_present_frame()
 * renders the scanlines. Fires from src/port/game_loop.c, not from hw.c.
 * Lets the harness capture the chip RAM state the renderer will actually see. */
extern void (*g_harness_prerender_hook)(void);

/* Native disk boot: when set, hw_read of $BFE000 with the title copper active
 * invokes this (it exits the interpreter cold-start coroutine to the frame loop). */
extern void (*g_hw_boot_handoff)(void);

/* Disk-boot coroutine: when set, hw_vblank_wait() yields to the frame driver.
 * The callback returns nonzero only when it actually parks the game thread;
 * main-thread interrupt handlers may reach the same wait without handing off. */
extern int (*g_hw_vblank_yield)(void);

/* The host's remaining per-frame work (audio tick + queue). Called when a frame
 * boundary is reached inside guest code on the host thread, where the main loop
 * is not going to come round for it. */
extern void (*g_hw_frame_audio)(void);

/* Guest cycles charged for blitter bus time (see hw_charge_blit). */
extern uint64_t g_hw_blit_cycles;

/* Set by src/port/game_loop.c when it owns the frame loop (presents explicitly once per frame).
 * Suppresses the VPOSR-read auto-present so presentation has a single driver. */
extern int g_hw_pc_owns_present;

/* True while the native gameplay renderer (BenRen) owns the frame. */
int hw_benren_active(void);
/* Re-send the whole framebuffer on the next present (after a mode change). */
void hw_fullscreen_refresh(void);

/* Returns the current COP1LC ($DFF080) value last written by the game. */
uint32_t hw_get_cop1lc(void);

/* Fired when the game commits the display copper pointer (writes COP1LC). The
 * disk-boot coroutine sets this to present at the true display-swap moment. */
extern void (*g_hw_cop1lc_present)(void);

/* Snapshot current hardware state into *s (used by comparison harness).
 * Only available when HARNESS_BUILD is defined. */
#ifdef HARNESS_BUILD
#include "harness/puae_state.h"
void hw_get_snap(FrameState *s);
void hw_load_audio_sync(const char *path);
void hw_seed_sync_regs(const struct FrameState *snap);
#endif
#ifdef __cplusplus
} /* extern "C" */
#endif
