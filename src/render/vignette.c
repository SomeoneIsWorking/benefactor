/* vignette.c — ambient darkness. See vignette.h. */
#include "render/vignette.h"
#include <stdint.h>

/* Full brightness out to CORE, falling smoothly to FLOOR at EDGE; both
 * distances are from the play area's centre, as a share of its width. */
#define VIGNETTE_CORE 0.20f
#define VIGNETTE_EDGE 0.62f
#define VIGNETTE_FLOOR 0.45f

static float vignette_brightness(float distance, float width) {
    float t = (distance - width * VIGNETTE_CORE) / (width * (VIGNETTE_EDGE - VIGNETTE_CORE));
    t = SDL_clamp(t, 0.0f, 1.0f);
    return 1.0f - t * t * (3.0f - 2.0f * t) * (1.0f - VIGNETTE_FLOOR);
}

static int vignette_make(Vignette *v, SDL_Renderer *r, int w, int h) {
    vignette_free(v);
    SDL_Texture *tex =
        SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, w, h);
    void *pixels = NULL;
    int pitch = 0;
    if (!tex || !SDL_LockTexture(tex, NULL, &pixels, &pitch)) {
        SDL_DestroyTexture(tex);
        return -1;
    }
    for (int y = 0; y < h; y++) {
        uint32_t *row = (uint32_t *)((uint8_t *)pixels + (size_t)y * (size_t)pitch);
        for (int x = 0; x < w; x++) {
            const float dx = (float)x + 0.5f - (float)w * 0.5f;
            const float dy = (float)y + 0.5f - (float)h * 0.5f;
            const float b = vignette_brightness(SDL_sqrtf(dx * dx + dy * dy), (float)w);
            row[x] = 0xFF000000u | (uint32_t)(b * 255.0f + 0.5f) * 0x010101u;
        }
    }
    SDL_UnlockTexture(tex);
    /* Smooth, unlike the artwork: this is light, not pixels. */
    SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_LINEAR);
    SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_MOD);
    v->tex = tex;
    v->w = w;
    v->h = h;
    return 0;
}

int vignette_draw(Vignette *v, SDL_Renderer *r, int w, int top, int bottom) {
    const int h = bottom - top;
    if (w <= 0 || h <= 0) {
        return 0;
    }
    if ((!v->tex || v->w != w || v->h != h) && vignette_make(v, r, w, h) != 0) {
        return -1;
    }
    const SDL_FRect area = {0.0f, (float)top, (float)w, (float)h};
    return SDL_RenderTexture(r, v->tex, NULL, &area) ? 0 : -1;
}

void vignette_free(Vignette *v) {
    SDL_DestroyTexture(v->tex);
    *v = (Vignette){0};
}
