/* staged_disks.cpp — the staged-upload disk-set resolver.
 *
 * See staged_disks.h. The staged set is either the three exact disk files or
 * one bounded ZIP archive containing them; both resolve into the store's
 * all-or-nothing promotion so a rejected upload never displaces the current
 * installation. */
#include "platform/staged_disks.h"

#include "platform/disk_identity.h"

#include <lucent/zip.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <string>
#include <vector>

namespace benefactor::platform {
namespace {

/* Names the disks not found yet; empty when all three are there. */
std::string missing_disks(const DiskSelectionStore::Paths &found) {
    std::string missing;
    for (std::size_t disk = 0; disk < found.size(); ++disk) {
        if (found[disk].empty()) {
            missing += (missing.empty() ? "" : ", ") + std::string{kDiskNames[disk]};
        }
    }
    return missing;
}

/* Unpack a ZIP into the store's import area and find the disks in it by their
 * contents, whatever they are called and whatever else is packed with them.
 * Returns why it cannot be used, or nothing. */
std::string disks_in_archive(DiskSelectionStore *store, const std::filesystem::path &archive,
                             DiskSelectionStore::Paths &found) {
    std::string failure;
    const auto pending = store->reserve_import(failure);
    if (pending.empty()) {
        return failure.empty() ? "The disk import area could not be prepared" : failure;
    }
    std::vector<std::filesystem::path> extracted;
    const lucent::zip::ExtractionLimits limits{.max_archive_bytes = 32ULL * 1024U * 1024U,
                                               .max_extracted_bytes = 64ULL * 1024U * 1024U,
                                               .max_entry_bytes = 32ULL * 1024U * 1024U,
                                               .max_entries = 1024U};
    if (!lucent::zip::extract_archive(archive, pending, extracted, failure, limits)) {
        return "The ZIP could not be read: " + failure;
    }
    std::string refusal;
    std::uintmax_t refused_size = 0;
    std::uintmax_t disk_size = 0;
    for (const auto &path : extracted) {
        std::error_code status;
        const std::uintmax_t size = std::filesystem::file_size(path, status);
        std::string reason;
        if (const auto disk = identify_disk(path, reason)) {
            found[*disk] = path;
            disk_size = size;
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
    return !refusal.empty() && refused_size == disk_size ? lacks + "\n" + refusal : lacks;
}

} // namespace

std::string validate_staged_disks(DiskSelectionStore *store,
                                  const std::vector<setup_ui::StagedFile> &files) {
    DiskSelectionStore::Paths found;
    const bool have_zip = std::ranges::any_of(files, &setup_ui::StagedFile::is_archive);
    if (have_zip) {
        if (files.size() != 1) {
            return "Provide either one ZIP or the three disk images, not both";
        }
        std::string refusal = disks_in_archive(store, files.front().path, found);
        if (!refusal.empty()) {
            std::string discard_error;
            store->discard_import(discard_error);
            return refusal;
        }
    } else {
        for (const setup_ui::StagedFile &file : files) {
            std::string refusal;
            const auto disk = identify_disk(file.path, refusal);
            if (!disk) {
                return refusal;
            }
            found[*disk] = file.path;
        }
        std::string missing = missing_disks(found);
        if (!missing.empty()) {
            return "Still needed: " + missing;
        }
    }
    std::string failure;
    if (!validate_set(found, failure)) {
        if (have_zip) {
            store->discard_import(failure);
        }
        return failure;
    }
    if (!have_zip) {
        // Direct picks are staged outside the store's managed slot, so move
        // them into the store's own import directory before publication: the
        // promotion contract accepts only paths it owns.
        const auto pending = store->create_import_directory(failure);
        if (pending.empty()) {
            return failure;
        }
        DiskSelectionStore::Paths relocated;
        for (std::size_t index = 0; index < found.size(); ++index) {
            const auto target = pending / kDiskNames[index];
            std::error_code status;
            std::filesystem::copy_file(found[index], target,
                                       std::filesystem::copy_options::overwrite_existing, status);
            if (status) {
                failure = "The chosen image could not be stored: " + status.message();
                store->discard_import(failure);
                return failure;
            }
            relocated[index] = target;
        }
        found = std::move(relocated);
    }

    DiskSelectionStore::Paths installed;
    std::string publish_error;
    if (!store->publish_import(found, installed, publish_error)) {
        return publish_error;
    }
    return {};
}

} // namespace benefactor::platform
