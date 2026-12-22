#include "port/state_history.h"

#include <utility>

namespace benefactor::state {

void History::record() {
    capture_head(head_);
    const auto memory = live_memory();
    if (newest_.empty()) {
        newest_.assign(memory.begin(), memory.end());
        newest_.insert(newest_.end(), head_.begin(), head_.end());
        return;
    }
    const std::span<const std::uint8_t> kept(newest_);
    Bytes patch;
    append_patch(patch, 0, memory, kept.first(memory.size()));
    append_patch(patch, memory.size(), head_, kept.subspan(memory.size()));
    patch.shrink_to_fit();
    copy_patched(patch, 0, memory, newest_);
    copy_patched(patch, memory.size(), head_, newest_);

    bytes_ += patch.size();
    patches_.push_back(std::move(patch));
    while (bytes_ > capacity_) {
        bytes_ -= patches_.front().size();
        patches_.pop_front();
    }
}

bool History::step_back() {
    if (patches_.empty()) {
        return false;
    }
    (void)apply_patch(patches_.back(), newest_);
    bytes_ -= patches_.back().size();
    patches_.pop_back();
    restore(newest_);
    return true;
}

} // namespace benefactor::state
