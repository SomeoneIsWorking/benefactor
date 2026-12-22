/* disk_forms.cpp — see disk_forms.h. */
#include "platform/disk_forms.h"

#include "platform/disk_identity.h"
#include "platform/lha_archive.h"
#include "platform/raw_disk.h"

#include <lucent/zip.h>

#include <algorithm>
#include <array>
#include <fstream>
#include <utility>

namespace benefactor::platform {
namespace {

constexpr lucent::zip::ExtractionLimits kLimits{.max_archive_bytes = 32ULL * 1024U * 1024U,
                                                .max_extracted_bytes = 64ULL * 1024U * 1024U,
                                                .max_entry_bytes = 32ULL * 1024U * 1024U,
                                                .max_entries = 1024U};

bool is_zip(std::span<const std::uint8_t> file) {
    constexpr auto kMagic = std::to_array<std::uint8_t>({'P', 'K', 3, 4});
    return file.size() > kMagic.size() && std::ranges::equal(file.first(kMagic.size()), kMagic);
}

bool write_image(const std::filesystem::path &path, std::span<const std::uint8_t> image) {
    std::ofstream file(path, std::ios::binary);
    file.write(reinterpret_cast<const char *>(image.data()),
               static_cast<std::streamsize>(image.size()));
    file.close();
    return !file.fail();
}

std::optional<FoundDisk> disk_in(const std::string &name, std::vector<std::uint8_t> content,
                                 std::string &reason) {
    if (content.size() == kAdfBytes) {
        if (const auto disk = adf_disk(content)) {
            return FoundDisk{.index = *disk, .content = std::move(content), .adf = true};
        }
    }
    const bool raw = is_raw_disk(content);
    if (raw) {
        std::string failure;
        auto image = image_from_raw_disk(content, failure);
        if (!image) {
            reason = name + " could not be used: " + failure +
                     ". It must be a copy of one of this "
                     "game's original disks.";
            return std::nullopt;
        }
        content = std::move(*image);
    }
    if (const auto disk = identify_image(content)) {
        return FoundDisk{.index = *disk, .content = std::move(content), .adf = false};
    }
    reason = raw ? name + " holds a disk of this game that is altered, damaged or from another "
                          "edition."
                 : describe_refusal(name, content);
    return std::nullopt;
}

} // namespace

std::optional<FoundDisk> read_disk(const std::filesystem::path &path, std::string &reason) {
    const std::string name = path.filename().string();
    auto content = read_disk_file(path);
    if (is_zip(content)) {
        std::vector<std::uint8_t> only;
        std::string failure;
        if (lucent::zip::read_single_entry(content, only, failure, kLimits)) {
            content = std::move(only);
        }
    }
    return disk_in(name, std::move(content), reason);
}

void DiskCollection::add(FoundDisk disk) {
    disk_bytes_ = disk.content.size();
    if (disk.adf) {
        copies_.add(disk.content);
    } else {
        images_[disk.index] = std::move(disk.content);
    }
}

void DiskCollection::refuse(std::string reason, std::uintmax_t size) {
    if (refusal_.empty() || size > refused_bytes_) {
        refusal_ = std::move(reason);
        refused_bytes_ = size;
    }
}

std::string DiskCollection::add_archive(const std::filesystem::path &archive,
                                        const std::filesystem::path &scratch) {
    const auto content = read_disk_file(archive);
    if (is_lha_archive(content)) {
        return add_lha(content);
    }
    std::string failure = add_zip(archive, scratch, false);
    std::error_code status;
    std::filesystem::remove_all(scratch, status);
    return failure;
}

std::string DiskCollection::add_lha(std::span<const std::uint8_t> archive) {
    std::string failure;
    const bool readable = unpack_lha(
        archive,
        [](std::size_t size) {
            return size == kDiskBytes || size == kAdfBytes;
        },
        [&](std::vector<std::uint8_t> content) {
            const std::size_t size = content.size();
            std::string reason;
            if (auto disk = disk_in("A disk in the archive", std::move(content), reason)) {
                add(std::move(*disk));
            } else {
                refuse(std::move(reason), size);
            }
        },
        failure);
    return readable ? std::string{} : "The LHA archive could not be read: " + failure + ".";
}

std::string DiskCollection::add_zip(const std::filesystem::path &archive,
                                    const std::filesystem::path &scratch, bool inner) {
    std::string failure;
    std::vector<std::filesystem::path> extracted;
    if (!lucent::zip::extract_archive(archive, scratch, extracted, failure, kLimits)) {
        return "The ZIP could not be read: " + failure;
    }
    for (std::size_t index = 0; index < extracted.size(); ++index) {
        const auto &path = extracted[index];
        auto content = read_disk_file(path);
        const std::size_t size = content.size();
        std::string reason;
        if (!inner && is_zip(content)) {
            reason = add_zip(path, scratch / ("inner-" + std::to_string(index)), true);
        } else if (is_lha_archive(content)) {
            reason = add_lha(content);
        } else if (auto disk = disk_in(path.filename().string(), std::move(content), reason)) {
            add(std::move(*disk));
        }
        if (!reason.empty()) {
            refuse(std::move(reason), size);
        }
    }
    return {};
}

std::string DiskCollection::store(const std::filesystem::path &directory,
                                  std::array<std::filesystem::path, 3> &stored) const {
    std::string missing;
    std::string partial;
    for (std::size_t disk = 0; disk < stored.size(); ++disk) {
        const std::string name = kDiskNames[disk];
        std::vector<std::uint8_t> image = images_[disk];
        if (image.empty()) {
            if (auto copied = copies_.image(disk)) {
                image = std::move(*copied);
            }
        }
        if (image.empty()) {
            std::string &list = copies_.found(disk) != 0 ? partial : missing;
            list += (list.empty() ? "" : ", ") + name;
            continue;
        }
        stored[disk] = directory / name;
        if (!write_image(stored[disk], image)) {
            return "The disks could not be stored: there may be no space left";
        }
    }
    if (!partial.empty()) {
        return "The ADF files do not hold all of " + partial +
               ": one of the three is missing, damaged or from a different version.";
    }
    if (missing.empty()) {
        return {};
    }
    // Beside real disks only a spoiled disk explains a missing one; a readme does not.
    const bool explained = !refusal_.empty() && refused_bytes_ >= disk_bytes_;
    return "Not found: " + missing + "." + (explained ? "\n" + refusal_ : "");
}

} // namespace benefactor::platform
