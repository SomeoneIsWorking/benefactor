#ifdef __cplusplus
extern "C" {
#endif

/* present_backend.h — the seam between "what to show" and "how to show it".
 *
 * The renderer (native_renderer.c) composes the final ARGB8888 output surface
 * (engine/hw.c: s_out, s_hw_out_w x HW_DISPLAY_H). The present backend
 * (present_sdl.c) owns the window and turns that surface, or the frame's sprite
 * list, into pixels on screen. engine/hw.c keeps composing s_out, pumping SDL
 * events, and pacing frames. */
#ifndef RENDER_PRESENT_BACKEND_H
#define RENDER_PRESENT_BACKEND_H

#include "render/effects_frame.h"
#include "render/scene.h"
#include <SDL3/SDL.h>
#include <stdint.h>

/* A small output-space rectangle of the composed surface that must show ON TOP
 * of a per-sprite scene present — the light PC overlays that draw into the
 * composed surface during live play (HUD status icons, the F3 profiler line).
 * Re-asserting just these rects lets the scene path keep running while they
 * are up (fast-forward / free cam no longer force the composite-blit path). */
typedef struct {
    int x, y, w, h;
} PresentRect;

typedef struct PresentBackend {
    const char *name; /* for the log */
    /* Create the window for `content_w` x `content_h` logical content (scaled to
     * the actual window). Returns 0 on success, -1 on failure. */
    int (*init)(const char *title, int content_w, int content_h);
    /* Upload `argb` (w x h, ARGB8888, row stride w*4) and present it to the window. */
    void (*present)(const uint32_t *argb, int w, int h);
    /* OPTIONAL (NULL = unsupported): present a BenRen frame PER-SPRITE — draw the
     * scene's quads to the window (world quads camera-projected, banner on top)
     * with the non-scene rows of `base` (top border + HUD) as the base layer,
     * instead of blitting the whole composed surface. `rects` (nrects entries,
     * may be NULL/0) are composed-surface regions carrying PC overlays to
     * re-assert on top of the scene (see PresentRect). */
    void (*present_scene)(const Scene *s, int y_lo, int y_hi, const uint32_t *base, int w, int h,
                          const PresentRect *rects, int nrects);
    /* OPTIONAL (NULL = unsupported): set the post-process effect params for the
     * NEXT present. They apply to present_scene only, so the software renderer
     * shows none. Called by hw.c each
     * frame with the renderer's published FxFrame (light + playfield + flags). */
    void (*set_effects)(const FxFrame *fx);
    /* Present in step with the display's flips, or without waiting for them. */
    void (*set_vsync)(int on);
    SDL_Window *(*window)(void); /* hw.c still pumps SDL events */
    void (*shutdown)(void);
} PresentBackend;

/* Make the window HIDDEN: it is created, rendered into and presented to exactly
 * as a shown one, but never appears on screen and never takes the focus.
 *
 * This is what an automated driver wants and `--headless` is not. Headless
 * skips render, compose and present altogether, and the teardown defect
 * tools/menu_soak.py exists to catch only reproduces when those run — measured,
 * twenty headless rounds passed on a build carrying it and the same twenty
 * windowed died on the eighth. A hidden window keeps every one of those steps
 * and only takes the picture off the screen.
 *
 * Set before the backend's init; afterwards it has no effect.
 *
 * present_window_flags carries it: the flags every backend's window wants, so
 * whether the game is on screen is decided in one place and not once per
 * backend. A backend adds whatever else its own surface needs. */
void present_backend_set_hidden(int hidden);
SDL_WindowFlags present_window_flags(void);

/* Install a callback that draws an in-game overlay over the presented frame —
 * the on-screen touch controls — after the game image and before present. The
 * backend calls it in output pixels. Pass NULL to remove it. */
void present_backend_set_frame_overlay(void (*overlay)(SDL_Renderer *renderer, SDL_Window *window));

const PresentBackend *present_backend_sdl(void);

#endif /* RENDER_PRESENT_BACKEND_H */
#ifdef __cplusplus
} /* extern "C" */
#endif
