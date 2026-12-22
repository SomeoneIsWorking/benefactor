#include "platform/disk_identity.h"

#include "platform/adf_disks.h"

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

/* The images adf_disks.h makes from ordinary ADF copies: the same data, and
 * nothing where the game reads nothing. */
constexpr std::array<std::string_view, 3> kAdfImageHashes = {
    "d5c636394a14ea2cd052ac371e6b7d6578f6aaf27226e3620e7a476196ea86a4",
    "2d83834d76b68963ae1c88e6723e8d2c04701c00da9f8ffc9ba34986e18074e0",
    "875b31aa5e9beab05c9de6861ba8e78439365fb04dd46163939776a2bef0fbb6"};

constexpr const char *kNeeded =
    "Needed: the game's three disks as .adf or .ipf files, or the files "
    "Disk.1, Disk.2 and Disk.3 of a WHDLoad install.";

/* A kind of file players choose that is not one of the disks, told by its first
 * bytes, and what to say about it. */
struct KnownKind {
    std::size_t offset;
    std::string_view magic;
    const char *is;
};

constexpr auto kKnownKinds = std::to_array<KnownKind>({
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
    {0, "PK\x03\x04",
     "is a ZIP. Choose one ZIP with all three disks in it, or three with one disk each."},
    {0, "7z\xBC\xAF", "is a 7z archive. Unpack it and choose the three disk files."},
    {0, "Rar!", "is a RAR archive. Unpack it and choose the three disk files."},
    {0, "\x1F\x8B", "is a gzip-packed file. Unpack it first."},
    {0,
     "\x7F"
     "ELF",
     "is a program, not a disk."},
});

std::string with_thousands(std::uintmax_t value) {
    std::string digits = std::to_string(value);
    for (auto at = static_cast<std::ptrdiff_t>(digits.size()) - 3; at > 0; at -= 3) {
        digits.insert(static_cast<std::size_t>(at), 1, ',');
    }
    return digits;
}

/* The CRC-32 (IEEE), in the eight digits kDiskCrcs is written in. */
std::string crc32_text(std::span<const std::uint8_t> content) {
    std::uint32_t crc = 0xFFFFFFFFU;
    for (const std::uint8_t byte : content) {
        crc ^= byte;
        for (int bit = 0; bit < 8; ++bit) {
            crc = (crc >> 1U) ^ ((crc & 1U) != 0 ? 0xEDB88320U : 0U);
        }
    }
    std::array<char, 9> digits{};
    std::snprintf(digits.data(), digits.size(), "%08X", static_cast<unsigned>(~crc));
    return digits.data();
}

bool is_disk(std::string_view digest, std::size_t index) {
    return digest == kDiskHashes[index] || digest == kAdfImageHashes[index];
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
    if (!digest || !is_disk(lucent::content::sha256_hex(*digest), index)) {
        error = digest
                    ? std::string{kDiskNames[index]} + " does not match the supported disk identity"
                    : hash_error;
        return false;
    }
    return true;
}

} // namespace

std::string describe_refusal(const std::string &name, std::span<const std::uint8_t> content) {
    if (content.size() == kDiskBytes) {
        return name + " has the right size but not the original contents (CRC " +
               crc32_text(content) + "): it is altered, damaged or from another edition. " +
               kNeeded;
    }
    if (content.size() == kAdfBytes) {
        return name +
               " is an ADF file, but none of this game's data was found in it. It is "
               "another disk, or a version that packs its data in a way the game does not "
               "know. " +
               kNeeded;
    }
    const std::string_view start(reinterpret_cast<const char *>(content.data()),
                                 std::min<std::size_t>(content.size(), 16));
    for (const KnownKind &kind : kKnownKinds) {
        if (start.size() >= kind.offset && start.substr(kind.offset).starts_with(kind.magic)) {
            return name + " " + kind.is + " " + kNeeded;
        }
    }
    return name + " is not one of the disks (" + with_thousands(content.size()) + " bytes). " +
           kNeeded;
}

std::optional<std::size_t> identify_image(std::span<const std::uint8_t> image) {
    if (image.size() != kDiskBytes) {
        return std::nullopt;
    }
    const std::string digest =
        lucent::content::sha256_hex(lucent::content::sha256(std::as_bytes(image)));
    for (std::size_t index = 0; index < kDiskHashes.size(); ++index) {
        if (is_disk(digest, index)) {
            return index;
        }
    }
    return std::nullopt;
}

std::vector<std::uint8_t> read_disk_file(const std::filesystem::path &path) {
    /* Larger than any raw-track copy of one floppy, and than an archive of three. */
    constexpr std::uintmax_t kMostBytes = 32ULL * 1024U * 1024U;
    std::error_code status;
    const std::uintmax_t size = std::filesystem::file_size(path, status);
    if (status) {
        return {};
    }
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(std::min(size, kMostBytes)));
    std::ifstream file(path, std::ios::binary);
    file.read(reinterpret_cast<char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    bytes.resize(static_cast<std::size_t>(file.gcount()));
    return bytes;
}

std::optional<std::size_t> identify_disk(const std::filesystem::path &path, std::string &reason) {
    const std::string name = path.filename().string();
    std::error_code status;
    if (!std::filesystem::is_regular_file(path, status) || status) {
        reason = name + " is not a file that can be read";
        return std::nullopt;
    }
    const auto content = read_disk_file(path);
    if (const auto disk = identify_image(content)) {
        return disk;
    }
    reason = content.size() == kAdfBytes && adf_disk(content)
                 ? name + " is an ADF file. Choose it on the setup screen: start the game without "
                          "naming disks."
                 : describe_refusal(name, content);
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
