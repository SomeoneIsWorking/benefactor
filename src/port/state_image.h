/* state_image.h — the whole game at one moment, as bytes.
 *
 * Guest memory, and a head of everything else: g_state, the runtime's CPU, clock
 * and image, and the native owners' parts (common/state_parts.h). Nothing in it
 * is a host stack: at the waits where saving is allowed, the guest's own CPU and
 * memory say where the game is (pc_savestate_allowed). */
#pragma once

#include "port/state_patch.h"

namespace benefactor::state {

/* An image is live_memory's bytes followed by the head's. */
std::size_t image_size();
std::span<const std::uint8_t> live_memory();
/* Only between frame steps, while the game thread is parked. */
void capture_head(Bytes &head);
/* Replaces the running game with `image`; the game thread starts again on it at
 * the next frame. `image` must be image_size() bytes in this build's layout. */
void restore(std::span<const std::uint8_t> image);

/* Differs between builds whose states do not fit each other. */
std::uint32_t layout();

} // namespace benefactor::state
