/* staged_disks.cpp — the staged-upload disk-set resolver.
 *
 * See staged_disks.h. The staged set is either files for the three disks or one
 * bounded archive with all of them; both resolve into the store's all-or-nothing
 * promotion so a rejected upload never displaces the current installation. */
#include "platform/staged_disks.h"

#include "platform/disk_forms.h"
#include "platform/disk_identity.h"

#include <algorithm>
#include <string>
#include <vector>

namespace benefactor::platform {
namespace {

std::string prepare_archive(const DiskSelectionStore &store, const std::filesystem::path &archive,
                            DiskSelectionStore::Paths &found) {
    std::string failure;
    const auto pending = store.reserve_import(failure);
    if (pending.empty()) {
        return failure.empty() ? "The disk import area could not be prepared" : failure;
    }
    return disks_in_archive(archive, pending, found);
}

/* Direct picks are staged outside the store's managed slot, so each is put into
 * the store's own import directory, as a disk image: the promotion accepts only
 * paths it owns. */
std::string prepare_files(const DiskSelectionStore &store,
                          const std::vector<setup_ui::StagedFile> &files,
                          DiskSelectionStore::Paths &found) {
    std::string failure;
    const auto pending = store.create_import_directory(failure);
    if (pending.empty()) {
        return failure;
    }
    for (const setup_ui::StagedFile &file : files) {
        const auto disk = read_disk(file.path, failure);
        if (!disk) {
            return failure;
        }
        const auto target = pending / kDiskNames[disk->index];
        if (!store_disk(file.path, *disk, target, failure)) {
            return failure;
        }
        found[disk->index] = target;
    }
    const std::string missing = missing_disks(found);
    return missing.empty() ? std::string{} : "Still needed: " + missing;
}

} // namespace

std::string validate_staged_disks(DiskSelectionStore *store,
                                  const std::vector<setup_ui::StagedFile> &files) {
    DiskSelectionStore::Paths found;
    const bool have_archive = std::ranges::any_of(files, &setup_ui::StagedFile::is_archive);
    if (have_archive && files.size() != 1) {
        return "Provide either one archive or the three disk files, not both";
    }
    std::string refusal = have_archive ? prepare_archive(*store, files.front().path, found)
                                       : prepare_files(*store, files, found);
    if (!refusal.empty() || !validate_set(found, refusal)) {
        std::string discard_error;
        store->discard_import(discard_error);
        return refusal;
    }
    DiskSelectionStore::Paths installed;
    std::string publish_error;
    if (!store->publish_import(found, installed, publish_error)) {
        return publish_error;
    }
    return {};
}

} // namespace benefactor::platform
