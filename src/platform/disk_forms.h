/* disk_forms.h — the forms the three disks are taken in.
 *
 * A file may be the disk image itself (disk_identity.h), hold its raw tracks
 * (raw_disk.h) or be an ordinary ADF with the game's data moved about
 * (adf_disks.h); an archive may hold several such files. Every form ends in one
 * of the known images or is refused. */
#pragma once

#include "platform/adf_disks.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace benefactor::platform {

struct FoundDisk {
    std::size_t index = 0;
    std::vector<std::uint8_t> content;
    /* `content` is an ordinary ADF: only all of them together make the images. */
    bool adf = false;
};

/* The disk a file is or holds, a ZIP of one file included. Empty when it is
 * none, with the reason and what is needed instead, in words for the player. */
std::optional<FoundDisk> read_disk(const std::filesystem::path &path, std::string &reason);

/* The disks found among the player's files. */
class DiskCollection {
  public:
    void add(FoundDisk disk);

    /* Look at every file of a ZIP or LHA archive, and of the archives in it, by
     * its contents, whatever it is called and whatever else is packed with it.
     * `scratch` must not exist and is removed. Returns why it cannot be read, or nothing. */
    std::string add_archive(const std::filesystem::path &archive,
                            const std::filesystem::path &scratch);

    /* Write the three disk images into `directory`. Returns what is missing, in
     * words for the player, or nothing. */
    std::string store(const std::filesystem::path &directory,
                      std::array<std::filesystem::path, 3> &stored) const;

  private:
    std::string add_zip(const std::filesystem::path &archive, const std::filesystem::path &scratch,
                        bool inner);
    std::string add_lha(std::span<const std::uint8_t> archive);
    void refuse(std::string reason, std::uintmax_t size);

    std::array<std::vector<std::uint8_t>, 3> images_;
    AdfCopies copies_;
    /* The largest file that was refused: the one the player took for a disk. */
    std::string refusal_;
    std::uintmax_t refused_bytes_ = 0;
    std::uintmax_t disk_bytes_ = 0;
};

} // namespace benefactor::platform
