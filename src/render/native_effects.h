/* native_effects.h — effect-flag resolution for the NATIVE (BenRen) renderer.
 *
 * Resolves the independent effect toggles from cfg into the FX_* bitmask the
 * renderer publishes. Only the HARDWARE renderer's per-sprite present draws them
 * (scene_sdl.c); in Vanilla/Software the flags are inert. */
#pragma once

/* FX_AMBIENT | FX_SHADOW, resolved live from the fx_* cfg knobs. */
int native_fx_flags(void);
