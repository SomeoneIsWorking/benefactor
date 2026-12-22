#include "platform/disk_identity.h"

#include <lucent/content.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <utility>

namespace benefactor::platform {

namespace {

constexpr std::array<std::uintmax_t, 3> kDiskSizes = {1003520, 1003520, 1003520};
constexpr std::array<const char *, 3> kDiskHashes = {
    "25416a6e390cbe94e4b2375c9513a2adf3411072fc5b6069ea34a0f3ff697916",
    "f3649c8db4adfce3c7da5e21cb018be098404771eceeec44741c2528e9071b73",
    "8dd262d02174a6706d5214b25f7bd9fc4bffe94761e16c209b880bc1dd8e7a42"};

bool validate_disk(const std::filesystem::path &path, std::size_t index, std::string &error) {
    std::error_code status;
    if (!std::filesystem::is_regular_file(path, status) || status) {
        error = std::string{kDiskNames[index]} + " is not a regular file";
        return false;
    }
    if (std::filesystem::file_size(path, status) != kDiskSizes[index] || status) {
        error = std::string{kDiskNames[index]} + " has the wrong size";
        return false;
    }
    std::string hash_error;
    const auto digest = lucent::content::sha256_file(path, hash_error);
    if (!digest || lucent::content::sha256_hex(*digest) != kDiskHashes[index]) {
        error = digest
                    ? std::string{kDiskNames[index]} + " does not match the supported disk identity"
                    : hash_error;
        return false;
    }
    return true;
}

} // namespace

bool validate_set(const std::array<std::filesystem::path, 3> &paths, std::string &error) {
    for (std::size_t index = 0; index < paths.size(); ++index) {
        if (!validate_disk(paths[index], index, error)) {
            return false;
        }
    }
    return true;
}

bool arrange_set(std::array<std::filesystem::path, 3> &paths, std::string &error) {
    std::array<std::filesystem::path, 3> arranged;
    for (std::size_t index = 0; index < arranged.size(); ++index) {
        const auto found = std::ranges::find_if(paths, [&](const std::filesystem::path &path) {
            std::string reason;
            return validate_disk(path, index, reason);
        });
        if (found == paths.end()) {
            error = std::string{kDiskNames[index]} + " is not among the files given";
            return false;
        }
        arranged[index] = *found;
    }
    paths = std::move(arranged);
    return true;
}

} // namespace benefactor::platform
