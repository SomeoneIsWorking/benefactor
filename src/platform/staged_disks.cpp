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
#include <utility>
#include <vector>

namespace benefactor::platform {
namespace {

/* The chosen files are staged outside the store's managed slot, so the disks are
 * put into the store's own import directory: the promotion accepts only paths
 * it owns. */
std::string prepare(const DiskSelectionStore &store, const std::vector<setup_ui::StagedFile> &files,
                    DiskSelectionStore::Paths &found) {
    std::string failure;
    const auto pending = store.create_import_directory(failure);
    if (pending.empty()) {
        return failure.empty() ? "The disk import area could not be prepared" : failure;
    }
    DiskCollection disks;
    for (const setup_ui::StagedFile &file : files) {
        if (file.is_archive) {
            failure = disks.add_archive(file.path, pending / "unpacked");
            if (!failure.empty()) {
                return failure;
            }
            continue;
        }
        auto disk = read_disk(file.path, failure);
        if (!disk) {
            return failure;
        }
        disks.add(std::move(*disk));
    }
    return disks.store(pending, found);
}

} // namespace

std::string validate_staged_disks(DiskSelectionStore *store,
                                  const std::vector<setup_ui::StagedFile> &files) {
    DiskSelectionStore::Paths found;
    const bool have_archive = std::ranges::any_of(files, &setup_ui::StagedFile::is_archive);
    if (have_archive && files.size() != 1) {
        return "Provide either one archive or the three disk files, not both";
    }
    std::string refusal = prepare(*store, files, found);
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
