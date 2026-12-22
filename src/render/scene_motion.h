/* scene_motion.h — where everything in the scene is BETWEEN two game ticks.
 *
 * The display flips at its own rate. For a flip part of the way from the last
 * tick to this one, every quad and the camera are placed that far between where
 * the two ticks put them, and the scene is drawn again. A quad is matched to the
 * last tick by the guest record it was drawn from (SceneQuad.key), never by draw
 * order or distance. Artwork is always this tick's. See docs/plans/0043. */
#ifndef RENDER_SCENE_MOTION_H
#define RENDER_SCENE_MOTION_H

#include "render/scene.h"

/* Before the scene is rebuilt: remember where this tick put everything. */
void scene_motion_remember(const Scene *s);
/* After it is rebuilt: match every quad to the remembered tick. */
void scene_motion_pair(const Scene *s);
/* The next tick does not follow from the last one: a level or savestate load. */
void scene_motion_cut(void);
/* Place the scene's draw_* fields `t` of the way (0..1) from the last tick to
 * this one. 1 is exactly the tick itself. */
void scene_motion_pose(Scene *s, double t);

/* Of this tick's quads that name a record, how many the last tick had too. */
void scene_motion_counts(int *keyed, int *matched);

#endif /* RENDER_SCENE_MOTION_H */
