/* adf_disks.h — the disk images made from ordinary ADF copies.
 *
 * An ordinary ADF holds AmigaDOS tracks, so it cannot be a copy of this game's
 * own disks: it is a version whose data somebody moved to such tracks. The game
 * reads its disks as a list of blocks, and those are the same data in another
 * place, even on another disk. This owner finds each block by its contents and
 * puts it where the game reads it. */
#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace benefactor::platform {

/* Every ordinary ADF of a double-density disk: 160 tracks of 11 sectors. */
inline constexpr std::size_t kAdfBytes = 901120;

/* Which of the three disks an ADF is, by the blocks it holds; empty when it
 * holds none. */
std::optional<std::size_t> adf_disk(std::span<const std::uint8_t> adf);

class AdfCopies {
  public:
    AdfCopies();

    /* Take whatever blocks this ADF holds. */
    void add(std::span<const std::uint8_t> adf);

    /* How many blocks of a disk the ADFs held so far. */
    [[nodiscard]] std::size_t found(std::size_t disk) const;

    /* The image of a disk, as large as the original's and empty outside the
     * blocks. Nothing while one of its blocks is missing. */
    [[nodiscard]] std::optional<std::vector<std::uint8_t>> image(std::size_t disk) const;

  private:
    std::vector<std::vector<std::uint8_t>> blocks_;
};

} // namespace benefactor::platform
