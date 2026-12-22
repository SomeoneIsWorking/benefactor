/* native_effects.c — resolve the three independent effect toggles from cfg.
 *
 * Effects belong to the per-sprite (HARDWARE) present: the native renderer
 * projects the light + playfield rows and publishes a FxFrame, and the backend
 * applies them. SDL draws the shadow; only Vulkan draws the ambient darkness. This file is the
 * single place that turns the user-facing knobs into the FX_* bitmask both the menu and the
 * shader-param path read.
 *
 *   fx_ambient — ambient darkness (vignette toward the view edges), bool
 *   fx_shadow  — drop shadow behind characters (player / Marry Men / enemies), bool
 *
 * The windowed game starts with fx_shadow on (config.c); fx_ambient is off. They are independent
 * and may combine. */
#include "port/config.h"
#include "render/effects_frame.h"

int native_fx_flags(void) {
    int f = 0;
    if (pc_cfg_bool("fx_ambient", 0)) {
        f |= FX_AMBIENT;
    }
    if (pc_cfg_bool("fx_shadow", 0)) {
        f |= FX_SHADOW;
    }
    return f;
}
