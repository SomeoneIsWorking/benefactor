/* disk_forms.h — the forms the three disks are taken in.
 *
 * A file may be the disk image itself (disk_identity.h) or hold its raw tracks
 * (raw_disk.h); an archive may hold several such files. Every form ends in one
 * of the three known images or is refused. */
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace benefactor::platform {

struct FoundDisk {
    std::size_t index = 0;
    /* The disk image, when the file holds it in another form; empty when the
     * file is the image. */
    std::vector<std::uint8_t> image;
};

/* The disk a file is or holds. Empty when it is none, with the reason and what
 * is needed instead, in words for the player. */
std::optional<FoundDisk> read_disk(const std::filesystem::path &path, std::string &reason);

/* Write a disk that `read_disk` found in `from` to `to`, as a disk image. */
bool store_disk(const std::filesystem::path &from, const FoundDisk &disk,
                const std::filesystem::path &to, std::string &error);

/* Unpack a ZIP or LHA archive into `directory`, which must not exist, and find
 * the disks in it by their contents, whatever they are called and whatever else
 * is packed with them. Returns why it cannot be used, or nothing. */
std::string disks_in_archive(const std::filesystem::path &archive,
                             const std::filesystem::path &directory,
                             std::array<std::filesystem::path, 3> &found);

/* Names the disks not found yet; empty when all three are there. */
std::string missing_disks(const std::array<std::filesystem::path, 3> &found);

} // namespace benefactor::platform
