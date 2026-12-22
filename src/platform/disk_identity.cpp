#include "platform/disk_identity.h"

#include <lucent/content.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <string_view>
#include <utility>

namespace benefactor::platform {

namespace {

constexpr std::array<std::string_view, 3> kDiskHashes = {
    "25416a6e390cbe94e4b2375c9513a2adf3411072fc5b6069ea34a0f3ff697916",
    "f3649c8db4adfce3c7da5e21cb018be098404771eceeec44741c2528e9071b73",
    "8dd262d02174a6706d5214b25f7bd9fc4bffe94761e16c209b880bc1dd8e7a42"};

constexpr const char *kNeeded =
    "Needed: copies of the original disks as .ipf or extended .adf files, or the files WHDLoad's "
    "installer makes from them (1,003,520 bytes each).";

/* A kind of file players choose that is not one of the disks, told by its first
 * bytes, and what to say about it. */
struct KnownKind {
    std::size_t offset;
    std::string_view magic;
    const char *is;
};

constexpr std::array<KnownKind, 12> kKnownKinds = {{
    {0, "CAPS",
     "is an IPF image. Choose it on the setup screen: start the game without naming disks."},
    {0, "SCP", "is a raw flux copy of a disk. The game cannot read that kind."},
    {0, "UAE-1ADF",
     "is an extended ADF image. Choose it on the setup screen: start the game without naming "
     "disks."},
    {0, "UAE--ADF",
     "is an extended ADF image. Choose it on the setup screen: start the game without naming "
     "disks."},
    {0, "DMS!", "is a DMS disk archive. The game cannot read that kind."},
    {2, "-lh",
     "is an LHA archive. Choose one archive on its own, with all three disk files in it."},
    {0, "PK\x03\x04", "is a ZIP. Choose one archive on its own, with all three disk files in it."},
    {0, "7z\xBC\xAF", "is a 7z archive. Unpack it and choose the three disk files."},
    {0, "Rar!", "is a RAR archive. Unpack it and choose the three disk files."},
    {0, "\x1F\x8B", "is a gzip-packed file. Unpack it first."},
    {0, "DOS",
     "is an ordinary Amiga disk copy. Such a copy cannot hold this game's original disks; "
     "a cracked version is not accepted."},
    {0,
     "\x7F"
     "ELF",
     "is a program, not a disk."},
}};

constexpr std::uintmax_t kOrdinaryAdfSize = 901120;

std::string with_thousands(std::uintmax_t value) {
    std::string digits = std::to_string(value);
    for (auto at = static_cast<std::ptrdiff_t>(digits.size()) - 3; at > 0; at -= 3) {
        digits.insert(static_cast<std::size_t>(at), 1, ',');
    }
    return digits;
}

/* The CRC-32 (IEEE) of a file, in the eight digits kDiskCrcs is written in. */
std::string crc32_of_file(const std::filesystem::path &path) {
    std::uint32_t crc = 0xFFFFFFFFU;
    std::ifstream file(path, std::ios::binary);
    std::array<char, 65536> block{};
    while (file.read(block.data(), block.size()) || file.gcount() > 0) {
        for (const char byte :
             std::string_view(block.data(), static_cast<std::size_t>(file.gcount()))) {
            crc ^= static_cast<unsigned char>(byte);
            for (int bit = 0; bit < 8; ++bit) {
                crc = (crc >> 1U) ^ ((crc & 1U) != 0 ? 0xEDB88320U : 0U);
            }
        }
    }
    std::array<char, 9> digits{};
    std::snprintf(digits.data(), digits.size(), "%08X", static_cast<unsigned>(~crc));
    return digits.data();
}

/* What a file that is none of the disks is, for the player. */
std::string describe_refusal(const std::filesystem::path &path, std::uintmax_t size) {
    const std::string name = path.filename().string();
    if (size == kDiskBytes) {
        return name + " has the right size but not the original contents (CRC " +
               crc32_of_file(path) + "): it is altered, damaged or from another edition. " +
               kNeeded;
    }
    std::array<char, 16> head{};
    std::ifstream file(path, std::ios::binary);
    file.read(head.data(), head.size());
    const std::string_view start(head.data(), static_cast<std::size_t>(file.gcount()));
    for (const KnownKind &kind : kKnownKinds) {
        if (start.size() >= kind.offset && start.substr(kind.offset).starts_with(kind.magic)) {
            return name + " " + kind.is + " " + kNeeded;
        }
    }
    if (size == kOrdinaryAdfSize) {
        return name +
               " is an ordinary ADF copy (901,120 bytes). Such a copy cannot hold this "
               "game's original disks. " +
               kNeeded;
    }
    return name + " is not one of the disks (" + with_thousands(size) + " bytes). " + kNeeded;
}

bool validate_disk(const std::filesystem::path &path, std::size_t index, std::string &error) {
    std::error_code status;
    if (!std::filesystem::is_regular_file(path, status) || status) {
        error = std::string{kDiskNames[index]} + " is not a regular file";
        return false;
    }
    if (std::filesystem::file_size(path, status) != kDiskBytes || status) {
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

std::optional<std::size_t> disk_with_digest(const lucent::content::Sha256 &digest) {
    const auto found = std::ranges::find(kDiskHashes, lucent::content::sha256_hex(digest));
    if (found == kDiskHashes.end()) {
        return std::nullopt;
    }
    return static_cast<std::size_t>(found - kDiskHashes.begin());
}

} // namespace

std::optional<std::size_t> identify_image(std::span<const std::uint8_t> image) {
    return disk_with_digest(lucent::content::sha256(std::as_bytes(image)));
}

std::optional<std::size_t> identify_disk(const std::filesystem::path &path, std::string &reason) {
    std::error_code status;
    if (!std::filesystem::is_regular_file(path, status) || status) {
        reason = path.filename().string() + " is not a file that can be read";
        return std::nullopt;
    }
    const std::uintmax_t size = std::filesystem::file_size(path, status);
    if (status) {
        reason = path.filename().string() + " could not be read: " + status.message();
        return std::nullopt;
    }
    if (size == kDiskBytes) {
        std::string hash_error;
        const auto digest = lucent::content::sha256_file(path, hash_error);
        if (!digest) {
            reason = path.filename().string() + " could not be read: " + hash_error;
            return std::nullopt;
        }
        if (const auto disk = disk_with_digest(*digest)) {
            return disk;
        }
    }
    reason = describe_refusal(path, size);
    return std::nullopt;
}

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
    for (const std::filesystem::path &path : paths) {
        const auto disk = identify_disk(path, error);
        if (!disk) {
            return false;
        }
        arranged[*disk] = path;
    }
    for (std::size_t index = 0; index < arranged.size(); ++index) {
        if (arranged[index].empty()) {
            error = std::string{kDiskNames[index]} + " is not among the files given";
            return false;
        }
    }
    paths = std::move(arranged);
    return true;
}

} // namespace benefactor::platform
