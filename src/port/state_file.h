/* state_file.h — one saved state on disk: when, where and what it looked like. */
#pragma once

#include "port/state_image.h"

#include <filesystem>
#include <optional>
#include <string>

namespace benefactor::state {

/* The picture the player saw, 0xRRGGBB. */
struct Picture {
    int width{};
    int height{};
    std::vector<std::uint32_t> pixels;
};

struct Label {
    std::string title;
    std::int64_t saved_at{}; /* seconds since 1970 */
    Picture picture;
    bool loadable{}; /* false: from a version whose states do not fit this one */
};

/* Replaces `path` only once the whole file is written. */
bool write_file(const std::filesystem::path &path, const std::string &title,
                const Picture &picture);
/* Everything but the state itself; nullopt when there is no readable file. */
std::optional<Label> read_label(const std::filesystem::path &path);
/* The state, ready for restore(); empty when missing, damaged or not loadable. */
Bytes read_image(const std::filesystem::path &path);

} // namespace benefactor::state
