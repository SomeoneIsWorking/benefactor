/* lha_archive.h — the files in an LHA archive, the Amiga's usual package and
 * the form WHDLoad games are passed on in. Reads stored (-lh0-) and -lh5- to
 * -lh7- entries with header levels 0 to 2, and checks each one's sum. */
#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <vector>

namespace benefactor::platform {

bool is_lha_archive(std::span<const std::uint8_t> file);

/* Unpack, one after the other, the entries whose unpacked size `wanted`
 * accepts, and hand each to `take`. False with the reason when the archive
 * cannot be read. */
bool unpack_lha(std::span<const std::uint8_t> file,
                const std::function<bool(std::size_t size)> &wanted,
                const std::function<void(std::vector<std::uint8_t> content)> &take,
                std::string &reason);

} // namespace benefactor::platform
