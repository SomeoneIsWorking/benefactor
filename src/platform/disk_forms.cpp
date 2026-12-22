/* disk_forms.cpp — see disk_forms.h. */
#include "platform/disk_forms.h"

#include "platform/disk_identity.h"
#include "platform/lha_archive.h"
#include "platform/raw_disk.h"

#include <lucent/zip.h>

#include <fstream>
#include <span>
#include <utility>

namespace benefactor::platform {
namespace {

using Paths = std::array<std::filesystem::path, 3>;

/* Larger than any raw-track copy of one floppy, and than an archive of three. */
constexpr std::size_t kMostBytes = 32U * 1024U * 1024U;
constexpr std::size_t kMagicBytes = 32;

/* The first `most` bytes of a file, or fewer when it is shorter. */
std::vector<std::uint8_t> read_start(const std::filesystem::path &path, std::size_t most) {
    std::error_code status;
    const std::uintmax_t size = std::filesystem::file_size(path, status);
    if (status) {
        return {};
    }
    std::vector<std::uint8_t> bytes(size < most ? static_cast<std::size_t>(size) : most);
    std::ifstream file(path, std::ios::binary);
    file.read(reinterpret_cast<char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    bytes.resize(static_cast<std::size_t>(file.gcount()));
    return bytes;
}

bool write_image(const std::filesystem::path &path, std::span<const std::uint8_t> image,
                 std::string &error) {
    std::ofstream file(path, std::ios::binary);
    file.write(reinterpret_cast<const char *>(image.data()),
               static_cast<std::streamsize>(image.size()));
    file.close();
    if (!file) {
        error = "The disk could not be stored: there may be no space left";
        return false;
    }
    return true;
}

std::string disks_in_lha(std::span<const std::uint8_t> archive,
                         const std::filesystem::path &directory, Paths &found) {
    std::error_code status;
    if (!std::filesystem::create_directories(directory, status)) {
        return "The disk import area could not be created";
    }
    std::string failure;
    bool altered = false;
    std::string store_failure;
    const bool readable = unpack_lha(
        archive,
        [](std::size_t size) {
            return size == kDiskBytes;
        },
        [&](const std::vector<std::uint8_t> &content) {
            const auto disk = identify_image(content);
            if (!disk) {
                altered = true;
                return;
            }
            const auto path = directory / kDiskNames[*disk];
            if (write_image(path, content, store_failure)) {
                found[*disk] = path;
            }
        },
        failure);
    if (!readable) {
        return "The LHA archive could not be read: " + failure + ".";
    }
    if (!store_failure.empty()) {
        return store_failure;
    }
    const std::string missing = missing_disks(found);
    if (missing.empty()) {
        return {};
    }
    const std::string lacks = "The LHA archive does not hold " + missing + ".";
    return altered ? lacks + "\nA disk in it is altered, damaged or from another edition." : lacks;
}

std::string disks_in_zip(const std::filesystem::path &archive,
                         const std::filesystem::path &directory, Paths &found) {
    std::string failure;
    std::vector<std::filesystem::path> extracted;
    const lucent::zip::ExtractionLimits limits{.max_archive_bytes = kMostBytes,
                                               .max_extracted_bytes = 64ULL * 1024U * 1024U,
                                               .max_entry_bytes = kMostBytes,
                                               .max_entries = 1024U};
    if (!lucent::zip::extract_archive(archive, directory, extracted, failure, limits)) {
        return "The ZIP could not be read: " + failure;
    }
    std::string refusal;
    std::uintmax_t refused_size = 0;
    std::uintmax_t disk_size = 0;
    for (const auto &path : extracted) {
        std::error_code status;
        const std::uintmax_t size = std::filesystem::file_size(path, status);
        std::string reason;
        if (const auto disk = read_disk(path, reason)) {
            disk_size = size;
            found[disk->index] = path;
            if (!disk->image.empty()) {
                const auto decoded = directory / "decoded-disks";
                std::filesystem::create_directories(decoded, status);
                found[disk->index] = decoded / kDiskNames[disk->index];
                if (!write_image(found[disk->index], disk->image, failure)) {
                    return failure;
                }
            }
        } else if (refusal.empty() || (!status && size > refused_size)) {
            // The largest refused file is the one the player took for a disk.
            refusal = std::move(reason);
            refused_size = status ? 0 : size;
        }
    }
    const std::string missing = missing_disks(found);
    if (missing.empty()) {
        return {};
    }
    if (disk_size == 0 && !refusal.empty()) {
        return "In the ZIP: " + refusal;
    }
    // Beside real disks only a spoiled disk explains a missing one; a readme does not.
    const std::string lacks = "The ZIP does not hold " + missing + ".";
    return !refusal.empty() && refused_size >= disk_size ? lacks + "\n" + refusal : lacks;
}

} // namespace

std::optional<FoundDisk> read_disk(const std::filesystem::path &path, std::string &reason) {
    if (!is_raw_disk(read_start(path, kMagicBytes))) {
        const auto disk = identify_disk(path, reason);
        return disk ? std::optional(FoundDisk{*disk, {}}) : std::nullopt;
    }
    const std::string name = path.filename().string();
    std::string failure;
    auto image = image_from_raw_disk(read_start(path, kMostBytes), failure);
    if (!image) {
        reason = name + " could not be used: " + failure +
                 ". It must be a copy of one of this "
                 "game's original disks.";
        return std::nullopt;
    }
    const auto disk = identify_image(*image);
    if (!disk) {
        reason = name + " holds a disk of this game that is altered, damaged or from another "
                        "edition.";
        return std::nullopt;
    }
    return FoundDisk{*disk, std::move(*image)};
}

bool store_disk(const std::filesystem::path &from, const FoundDisk &disk,
                const std::filesystem::path &to, std::string &error) {
    if (!disk.image.empty()) {
        return write_image(to, disk.image, error);
    }
    std::error_code status;
    std::filesystem::copy_file(from, to, std::filesystem::copy_options::overwrite_existing, status);
    if (status) {
        error = "The chosen image could not be stored: " + status.message();
        return false;
    }
    return true;
}

std::string disks_in_archive(const std::filesystem::path &archive,
                             const std::filesystem::path &directory, Paths &found) {
    if (is_lha_archive(read_start(archive, kMagicBytes))) {
        return disks_in_lha(read_start(archive, kMostBytes), directory, found);
    }
    return disks_in_zip(archive, directory, found);
}

std::string missing_disks(const Paths &found) {
    std::string missing;
    for (std::size_t disk = 0; disk < found.size(); ++disk) {
        if (found[disk].empty()) {
            missing += (missing.empty() ? "" : ", ") + std::string{kDiskNames[disk]};
        }
    }
    return missing;
}

} // namespace benefactor::platform
