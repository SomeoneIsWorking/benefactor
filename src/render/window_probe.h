/* window_probe.h — read back what the WINDOW shows, and set its size.
 *
 * /fb.ppm is the composed surface, before the backend scales it or draws its
 * sprites. A fault that only exists at a window's scale is invisible there
 * (docs/issues/0039), so the backend offers its finished frame here just before
 * it presents. Any thread may ask; the presenting thread answers. */
#ifndef RENDER_WINDOW_PROBE_H
#define RENDER_WINDOW_PROBE_H

#include <SDL3/SDL.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The next presented frame as RGB24 with no row padding, or NULL when none was
 * presented in time (headless, or a backend without the probe). SDL_DestroySurface
 * the result. */
SDL_Surface *window_probe_capture(void);

/* Resize the window, in window units, before the next present. */
void window_probe_resize(int width, int height);

/* The backend's side: the frame is drawn and about to be presented. */
void window_probe_before_present(SDL_Renderer *renderer, SDL_Window *window);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* RENDER_WINDOW_PROBE_H */
