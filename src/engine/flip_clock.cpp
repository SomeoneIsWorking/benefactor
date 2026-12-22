#include "engine/flip_clock.h"

#include <algorithm>

namespace benefactor::engine {

namespace {

/* Time a picture needs to reach the display, at most a quarter of a refresh. */
constexpr std::uint64_t kLead = 1500000;

} // namespace

FlipClock::Nanoseconds FlipClock::lead() const noexcept {
    return std::min(kLead, refresh_ / 4);
}

void FlipClock::set_refresh(Nanoseconds refresh) noexcept {
    if (refresh == refresh_) {
        return;
    }
    refresh_ = refresh;
    last_ = 0;
}

FlipClock::Nanoseconds FlipClock::next(Nanoseconds now) const noexcept {
    if (refresh_ == 0) {
        return now;
    }
    const Nanoseconds ready = now + lead();
    if (last_ == 0) {
        return ready;
    }
    if (ready <= last_ + refresh_) {
        return last_ + refresh_;
    }
    const Nanoseconds past = ready - last_;
    return last_ + (past + refresh_ - 1) / refresh_ * refresh_;
}

void FlipClock::presented(Nanoseconds flip, Nanoseconds returned) noexcept {
    shown_++;
    if (last_ != 0 && refresh_ != 0 && flip > last_) {
        missed_ += (flip - last_ + refresh_ / 2) / refresh_ - 1;
    }
    last_ = std::max(flip, returned);
}

void FlipClock::forget_measurements() noexcept {
    shown_ = 0;
    missed_ = 0;
}

} // namespace benefactor::engine
