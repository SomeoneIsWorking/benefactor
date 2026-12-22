/* present_sdl.c — the default present backend: SDL_Renderer + streaming texture.
 *
 * This is the exact path that lived in engine/hw.c before the backend seam; it is
 * behavior-identical. Also hosts present_backend_select() (always built), which
 * routes to the Vulkan backend when this build has one. */
#include "common/log.h"
#include "render/present_backend.h"
#include "render/scene_sdl.h"
#include "render/window_probe.h"
#include <string.h>

static SDL_Window *s_window = NULL;
static SDL_Renderer *s_renderer = NULL;
static SDL_Texture *s_texture = NULL;
static void (*s_frame_overlay)(SDL_Renderer *, SDL_Window *) = NULL;
static int s_content_w = 0, s_content_h = 0;
static SceneSdlCache s_scene_cache = {0}; /* persistent atlas/base for present_scene */

/* The content (output-surface) size can change at runtime — the widescreen
 * option in the pause menu / auto mode. Recreate the streaming texture and
 * logical size to match before the next upload. */
static int sdl_ensure_content(int w, int h) {
    if (w == s_content_w && h == s_content_h && s_texture) {
        return 0;
    }
    if (s_texture) {
        SDL_DestroyTexture(s_texture);
    }
    s_texture =
        SDL_CreateTexture(s_renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, w, h);
    if (!s_texture) {
        return -1;
    }
    SDL_SetRenderLogicalPresentation(s_renderer, w, h, SDL_LOGICAL_PRESENTATION_LETTERBOX);
    s_content_w = w;
    s_content_h = h;
    return 0;
}

/* Lives here because this file is always built, Vulkan or not, and both
 * backends have to read the same answer before they create their window. */
static int s_hidden = 0;

void present_backend_set_hidden(int hidden) {
    s_hidden = !!hidden;
}

SDL_WindowFlags present_window_flags(void) {
    return s_hidden ? SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIDDEN : SDL_WINDOW_RESIZABLE;
}

static int sdl_init(const char *title, int content_w, int content_h) {
    s_window = SDL_CreateWindow(title, content_w * 2, content_h * 2, present_window_flags());
    if (!s_window) {
        return -1;
    }

    /* No PRESENTVSYNC: vsync would lock the game to the monitor's refresh
     * (e.g. 60 Hz -> 20% too fast). hw_present_frame paces to PAL 50 Hz. */
    s_renderer = SDL_CreateRenderer(s_window, NULL);
    if (!s_renderer) {
        s_renderer = SDL_CreateRenderer(s_window, "software");
    }
    if (!s_renderer) {
        return -1;
    }
    /* SDL3 defaults texture scaling to linear filtering. The Amiga output is
     * indexed/pixel-authored artwork, so linear sampling creates the blurry
     * HiDPI result reported by users and also softens BenRen's per-sprite path.
     * Set the renderer default once so every streaming texture created by this
     * backend, including scene_sdl's atlas and base textures, shares the same
     * nearest-neighbour policy. Vulkan configures its sampler independently. */
    if (!SDL_SetDefaultTextureScaleMode(s_renderer, SDL_SCALEMODE_NEAREST)) {
        benefactor_log_write(BENEFACTOR_LOG_ERROR, "render",
                             "cannot configure SDL nearest texture scaling: %s", SDL_GetError());
        return -1;
    }

    return sdl_ensure_content(content_w, content_h);
}

/* The overlay is drawn in output pixels, not in the game's logical units: the
 * controls must be crisp at the display's resolution instead of inheriting the
 * low-resolution frame's upscaling. Logical presentation is suspended for the
 * overlay pass and restored for the next frame's game blit. */
static void sdl_draw_overlay(int content_w, int content_h) {
    if (s_frame_overlay == NULL) {
        return;
    }
    SDL_SetRenderLogicalPresentation(s_renderer, 0, 0, SDL_LOGICAL_PRESENTATION_DISABLED);
    s_frame_overlay(s_renderer, s_window);
    SDL_SetRenderLogicalPresentation(s_renderer, content_w, content_h,
                                     SDL_LOGICAL_PRESENTATION_LETTERBOX);
}

/* The frame background belongs to the presenter: the area the game does not
 * cover (letterbox bars, the window beside a 4:3 frame on a wide display) is
 * black, not whatever colour the previous pass left the renderer set to. The
 * touch overlay draws light glyphs through the same renderer, so an inherited
 * clear colour showed up as pale bars around the playfield. */
static void sdl_clear_frame(void) {
    SDL_SetRenderDrawColor(s_renderer, 0, 0, 0, 255);
    SDL_RenderClear(s_renderer);
}

static void sdl_present(const uint32_t *argb, int w, int h) {
    if (sdl_ensure_content(w, h) != 0) {
        return;
    }
    SDL_UpdateTexture(s_texture, NULL, argb, w * 4);
    sdl_clear_frame();
    SDL_RenderTexture(s_renderer, s_texture, NULL, NULL);
    sdl_draw_overlay(w, h);
    window_probe_before_present(s_renderer, s_window);
    SDL_RenderPresent(s_renderer);
}

/* The scene is drawn into an off-screen canvas at a WHOLE multiple of the content
 * size, and that one picture is scaled to the window. Drawn straight to the
 * window at a fractional scale, a tile edge can land exactly on a pixel centre;
 * some drivers then sample one row past the tile, into its atlas neighbour, and
 * every tile on that edge does it at once: a line of stray pixels across the
 * screen (docs/issues/0039). At a whole multiple no edge meets a pixel centre. */
#define CANVAS_MAX_SCALE 8
static SDL_Texture *s_canvas = NULL;
static int s_canvas_w = 0, s_canvas_h = 0, s_canvas_scale = 0;

static void sdl_canvas_free(void) {
    if (s_canvas) {
        SDL_DestroyTexture(s_canvas);
    }
    s_canvas = NULL;
}

/* The smallest whole scale that is no coarser than the window. */
static int sdl_canvas_scale(int w, int h) {
    int out_w = 0, out_h = 0;
    SDL_GetRenderOutputSize(s_renderer, &out_w, &out_h);
    int scale = 1;
    while (scale < CANVAS_MAX_SCALE && w * scale < out_w && h * scale < out_h) {
        scale++;
    }
    const Sint64 largest = SDL_GetNumberProperty(SDL_GetRendererProperties(s_renderer),
                                                 SDL_PROP_RENDERER_MAX_TEXTURE_SIZE_NUMBER, 0);
    while (scale > 1 && largest > 0 && (w * scale > largest || h * scale > largest)) {
        scale--;
    }
    return scale;
}

static int sdl_canvas_ensure(int w, int h) {
    const int scale = sdl_canvas_scale(w, h);
    if (s_canvas && s_canvas_w == w && s_canvas_h == h && s_canvas_scale == scale) {
        return 0;
    }
    sdl_canvas_free();
    s_canvas = SDL_CreateTexture(s_renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET,
                                 w * scale, h * scale);
    if (!s_canvas) {
        return -1;
    }
    SDL_SetTextureBlendMode(s_canvas, SDL_BLENDMODE_NONE);
    s_canvas_w = w;
    s_canvas_h = h;
    s_canvas_scale = scale;
    return 0;
}

/* P4 — windowed PER-SPRITE present: draw the BenRen draw list (base rows +
 * camera-projected world quads + banner) instead of blitting the composed
 * surface. Verified byte-identical to the composed surface via
 * scene_sdl_window_selftest (harness `scenewin`). */
static void sdl_present_scene(const Scene *s, int y_lo, int y_hi, const uint32_t *base, int w,
                              int h, const PresentRect *rects, int nrects) {
    if (sdl_ensure_content(w, h) != 0) {
        return;
    }
    int drawn = 0;
    if (sdl_canvas_ensure(w, h) == 0 && SDL_SetRenderTarget(s_renderer, s_canvas)) {
        SDL_SetRenderScale(s_renderer, (float)s_canvas_scale, (float)s_canvas_scale);
        drawn = scene_draw_sdl_window(s_renderer, s, y_lo, y_hi, base, w, h, &s_scene_cache) == 0;
        /* PC overlay rects (HUD icons / profiler): re-assert those regions of the
         * composed surface, which the cache's base texture holds, over the scene. */
        for (int i = 0; drawn && i < nrects; i++) {
            SDL_FRect rect = {(float)rects[i].x, (float)rects[i].y, (float)rects[i].w,
                              (float)rects[i].h};
            SDL_RenderTexture(s_renderer, s_scene_cache.base, &rect, &rect);
        }
        SDL_SetRenderTarget(s_renderer, NULL);
    }
    if (!drawn) {
        /* SDL failure mid-frame: fall back to the plain blit so the user
         * still sees the (identical) composed frame. */
        sdl_present(base, w, h);
        return;
    }
    sdl_clear_frame();
    SDL_RenderTexture(s_renderer, s_canvas, NULL, NULL);
    sdl_draw_overlay(w, h);
    window_probe_before_present(s_renderer, s_window);
    SDL_RenderPresent(s_renderer);
}

static void sdl_set_effects(const FxFrame *fx) {
    s_scene_cache.shadows = fx->valid && (fx->flags & FX_SHADOW);
}

static SDL_Window *sdl_window(void) {
    return s_window;
}

static void sdl_shutdown(void) {
    scene_sdl_cache_free(&s_scene_cache);
    sdl_canvas_free();
    if (s_texture) {
        SDL_DestroyTexture(s_texture);
    }
    if (s_renderer) {
        SDL_DestroyRenderer(s_renderer);
    }
    if (s_window) {
        SDL_DestroyWindow(s_window);
    }
    s_texture = NULL;
    s_renderer = NULL;
    s_window = NULL;
    s_content_w = s_content_h = 0;
}

static const PresentBackend SDL_BACKEND = {
    "sdl",           sdl_init,    sdl_present, sdl_present_scene,
    sdl_set_effects, /* the per-sprite scene only; a composed blit has none */
    sdl_window,      sdl_shutdown};

const PresentBackend *present_backend_sdl(void) {
    return &SDL_BACKEND;
}

void present_backend_set_frame_overlay(void (*overlay)(SDL_Renderer *, SDL_Window *)) {
    s_frame_overlay = overlay;
}

const PresentBackend *present_backend_select(const char *name) {
#ifdef BENEFACTOR_HAVE_VULKAN
    if (name && !strcmp(name, "vulkan")) {
        const PresentBackend *vk = present_backend_vulkan();
        if (vk) {
            return vk;
        }
        benefactor_log_write(BENEFACTOR_LOG_WARNING, "render",
                             "Vulkan backend unavailable at runtime; using SDL");
        return present_backend_sdl();
    }
#else
    if (name && !strcmp(name, "vulkan")) {
        benefactor_log_write(BENEFACTOR_LOG_INFO, "render",
                             "built without Vulkan support; using SDL");
    }
#endif
    return present_backend_sdl();
}
