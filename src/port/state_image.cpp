#include "port/state_image.h"

#include "common/state_parts.h"
#include "port/port_internal.h"

#include <cstring>

namespace benefactor::state {

static std::size_t head_size() {
    return sizeof g_state + rt_state_size() + state_parts_size();
}

std::size_t image_size() {
    return RT_MEM_SIZE + head_size();
}

std::uint32_t layout() {
    std::uint32_t hash = state_parts_layout();
    for (const std::size_t size : {sizeof g_state, rt_state_size(), std::size_t{RT_MEM_SIZE}}) {
        hash = (hash ^ static_cast<std::uint32_t>(size)) * 16777619u;
    }
    return hash;
}

void capture_head(Bytes &head) {
    head.resize(head_size());
    std::uint8_t *at = head.data();
    std::memcpy(at, &g_state, sizeof g_state);
    at += sizeof g_state;
    rt_state_save(at);
    at += rt_state_size();
    state_parts_save(at);
}

std::span<const std::uint8_t> live_memory() {
    return {g_mem, RT_MEM_SIZE};
}

void restore(std::span<const std::uint8_t> image) {
    /* Reads the disks into guest memory the first time, so before it is replaced. */
    pc_preload_all_level_names();
    const std::uint8_t *at = image.data();
    std::memcpy(g_mem, at, RT_MEM_SIZE);
    at += RT_MEM_SIZE;
    std::memcpy(&g_state, at, sizeof g_state);
    at += sizeof g_state;
    rt_state_load(&s_game_ctx, at);
    at += rt_state_size();
    state_parts_load(at);
    /* This process may never have reached the screen the state is on. */
    pc_register_wait_idioms(1u << (s_game_ctx.image.kind - 1u), 0u, RT_MEM_SIZE);
    native_render_state_restored();
    pc_game_thread_restart_here();
}

} // namespace benefactor::state
