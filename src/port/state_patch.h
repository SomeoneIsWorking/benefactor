/* state_patch.h — the difference between two equal-sized buffers, as runs.
 *
 * A saved state is 8 MB of which a frame changes a few tens of kilobytes. The
 * rewind history keeps only those (state_history.h), and a save file keeps the
 * difference from all zeroes (state_file.h). */
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace benefactor::state {

using Bytes = std::vector<std::uint8_t>;

/* Append the runs that turn `from` into `to`, each placed at `offset` plus where
 * it is. An empty `from` stands for zeroes. */
void append_patch(Bytes &patch, std::size_t offset, std::span<const std::uint8_t> from,
                  std::span<const std::uint8_t> to);

/* Copy into `target`, wherever `patch` has a run, the bytes `source` has there.
 * `source` starts at `offset` of what the patch covers; runs outside it are left. */
void copy_patched(std::span<const std::uint8_t> patch, std::size_t offset,
                  std::span<const std::uint8_t> source, std::span<std::uint8_t> target);

/* Write a patch's runs into `target`. False, with `target` partly written, if a
 * run does not fit: the patch came from a damaged file. */
bool apply_patch(std::span<const std::uint8_t> patch, std::span<std::uint8_t> target);

} // namespace benefactor::state
