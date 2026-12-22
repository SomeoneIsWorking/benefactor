/* raw_disk.h — disk images made from raw tracks.
 *
 * A preserved floppy (.ipf, extended .adf) keeps each track as the bits that
 * were on the disk. This owner reads those containers, decodes the game's own
 * track format, and gives the 1,003,520-byte image WHDLoad's imager makes from
 * the same disk. It decides nothing about identity: the caller checks the
 * image's contents (disk_identity.h). */
#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace benefactor::platform {

/* Whether a file that starts with these bytes is a raw-track container. */
bool is_raw_disk(std::span<const std::uint8_t> file);

/* The disk image held in a raw-track container, or nothing with the reason,
 * which names the first track that could not be read. */
std::optional<std::vector<std::uint8_t>> image_from_raw_disk(std::span<const std::uint8_t> file,
                                                             std::string &reason);

} // namespace benefactor::platform
