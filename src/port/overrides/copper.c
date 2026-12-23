/* src/port/overrides/copper.c — Copper list rebuild helpers and frame-level overrides */
#include "port/frame_accounting.h"
#include "port/port_internal.h"

#include "main_symbols.h"

/* $0041A4 — per-frame blitter setup for sprite rendering. Counted: this is the
 * intro/title screen's redraw, and comparing its rate to the presented frame
 * rate says whether the screen is being stepped faster than it is shown. */
void native_sprite_blitter_setup(M68KCtx *ctx) {
    pc_note_title_draw();
    rt_call(ctx, ctx->image, MAIN_copper_blit_setup);
}

/* $003488 — per-frame game logic entry (car-demo screen) */
