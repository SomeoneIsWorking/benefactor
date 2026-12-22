/* save_import.h — a launcher's folder without saves starts from a copy of the ones
 * the player already has. */
#pragma once

#include <filesystem>
#include <span>
#include <string>

namespace benefactor::saves {

/* Progress or a saved state of this game in `folder`? */
bool present(const std::filesystem::path &folder);

/* When `to` has none, copies those of the first folder in `from` that does, with
 * its settings when `to` has none of those either. Replaces nothing, and changes
 * nothing in `from`. An interrupted copy is finished or started over by the next
 * call, never taken for the player's saves. Returns the folder copied from, or an
 * empty path; `error` says why a copy failed. */
std::filesystem::path import(const std::filesystem::path &to,
                             std::span<const std::filesystem::path> from, std::string &error);

} // namespace benefactor::saves
