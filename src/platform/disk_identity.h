/* disk_identity.h — the shipped disk-set identity owner.
 *
 * One authoritative statement of the three disk names, sizes, and digests,
 * plus validation over an ordered path set. desktop_setup (native file
 * dialog) and the Android/browser setup host both consume this; neither
 * re-derives the identity. */
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace benefactor::platform {

/* Defined here rather than declared here: this is a C++ header with no C
 * caller, so the names are a constant the compiler can see, not a symbol every
 * translation unit has to be told exists and a linker has to resolve. */
inline constexpr const char *const kDiskNames[3] = {"Disk.1", "Disk.2", "Disk.3"};

inline constexpr std::size_t kDiskBytes = 1003520;

/* The CRC-32 of each disk, for the player to compare: disk image lists name files
 * by it. Identity itself is by SHA-256. */
inline constexpr const char *const kDiskCrcs[3] = {"97DD4424", "B4351245", "F3C54B24"};

/* Which of the three disks a file is, by its contents: its name does not matter.
 * Empty when it is none of them, with `reason` naming the file, what it is and
 * what is needed instead, in words for the player. */
std::optional<std::size_t> identify_disk(const std::filesystem::path &path, std::string &reason);

/* Which of the three disks these bytes are, if any. */
std::optional<std::size_t> identify_image(std::span<const std::uint8_t> image);

/* What a file that is none of the disks is and what is needed, for the player. */
std::string describe_refusal(const std::string &name, std::span<const std::uint8_t> content);

/* A file the player chose, up to a size no form of the disks exceeds. */
std::vector<std::uint8_t> read_disk_file(const std::filesystem::path &path);

/* Put three paths in disk order, whichever order they came in. False, with the
 * reason, unless they are the three shipped disks. */
bool arrange_set(std::array<std::filesystem::path, 3> &paths, std::string &error);

/* Validate three paths against the shipped Disk.1-3 identity, in order.
 * Writes a human-readable reason into `error` on failure. Returns true when
 * the set matches. */
bool validate_set(const std::array<std::filesystem::path, 3> &paths, std::string &error);

} // namespace benefactor::platform
