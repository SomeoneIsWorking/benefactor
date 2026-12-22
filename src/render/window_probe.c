#include "render/window_probe.h"

#define CAPTURE_TIMEOUT_MS 2000

static SDL_AtomicInt s_wanted;               /* a capture is being waited for */
static SDL_AtomicInt s_resize_w, s_resize_h; /* 0 = no resize asked for */
static void *s_captured;                     /* SDL_Surface *, handed over atomically */

SDL_Surface *window_probe_capture(void) {
    SDL_DestroySurface(SDL_SetAtomicPointer(&s_captured, NULL)); /* a late answer to an old ask */
    SDL_SetAtomicInt(&s_wanted, 1);
    for (int waited = 0; waited < CAPTURE_TIMEOUT_MS; waited++) {
        SDL_Surface *frame = SDL_SetAtomicPointer(&s_captured, NULL);
        if (frame) {
            return frame;
        }
        SDL_Delay(1);
    }
    SDL_SetAtomicInt(&s_wanted, 0);
    return NULL;
}

void window_probe_resize(int width, int height) {
    SDL_SetAtomicInt(&s_resize_w, width);
    SDL_SetAtomicInt(&s_resize_h, height);
}

void window_probe_before_present(SDL_Renderer *renderer, SDL_Window *window) {
    if (SDL_SetAtomicInt(&s_wanted, 0)) {
        /* The whole output, not the letterboxed content a logical presentation
         * would hand back. */
        int w = 0, h = 0;
        float sx = 1.0f, sy = 1.0f;
        SDL_RendererLogicalPresentation mode;
        SDL_GetRenderLogicalPresentation(renderer, &w, &h, &mode);
        SDL_GetRenderScale(renderer, &sx, &sy);
        SDL_SetRenderLogicalPresentation(renderer, 0, 0, SDL_LOGICAL_PRESENTATION_DISABLED);
        SDL_Surface *raw = SDL_RenderReadPixels(renderer, NULL);
        SDL_SetRenderLogicalPresentation(renderer, w, h, mode);
        SDL_SetRenderScale(renderer, sx, sy);
        SDL_Surface *rgb = raw ? SDL_CreateSurface(raw->w, raw->h, SDL_PIXELFORMAT_RGB24) : NULL;
        if (rgb) {
            SDL_BlitSurface(raw, NULL, rgb, NULL);
            for (int y = 1; y < rgb->h; y++) { /* close up the row padding */
                SDL_memmove((Uint8 *)rgb->pixels + (size_t)y * rgb->w * 3,
                            (Uint8 *)rgb->pixels + (size_t)y * rgb->pitch, (size_t)rgb->w * 3);
            }
        }
        SDL_DestroySurface(raw);
        SDL_DestroySurface(SDL_SetAtomicPointer(&s_captured, rgb));
    }
    const int resize_w = SDL_SetAtomicInt(&s_resize_w, 0);
    if (resize_w > 0) {
        SDL_SetWindowSize(window, resize_w, SDL_GetAtomicInt(&s_resize_h));
    }
}
