/* vignette.h — ambient darkness: the play area dimmed towards its edges.
 *
 * One small brightness texture, multiplied over the world quads. It is computed
 * again only when the play area's size changes. */
#ifndef RENDER_VIGNETTE_H
#define RENDER_VIGNETTE_H

#include <SDL3/SDL.h>

/* Zero-initialize before first use. The texture belongs to one SDL_Renderer:
 * free it while that renderer is alive. */
typedef struct {
    SDL_Texture *tex;
    int w, h;
} Vignette;

/* Darken the w x (bottom - top) play area of the current render target.
 * Returns 0, or -1 on an SDL error. */
int vignette_draw(Vignette *v, SDL_Renderer *r, int w, int top, int bottom);
void vignette_free(Vignette *v);

#endif
