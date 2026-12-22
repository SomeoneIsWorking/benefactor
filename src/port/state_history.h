/* state_history.h — the last minutes of play, for rewinding.
 *
 * The newest state is kept whole; every older one as the patch that turns the
 * one after it back into it. Bounded by memory, oldest dropped first. */
#pragma once

#include "port/state_image.h"

#include <deque>

namespace benefactor::state {

class History final {
  public:
    explicit History(std::size_t capacity) : capacity_(capacity) {
    }
    /* Remember the game as it stands. */
    void record();
    /* Put the game back to the state before the newest one, and forget the
     * newest. False when there is nothing older. */
    bool step_back();
    [[nodiscard]] std::size_t steps() const {
        return patches_.size();
    }
    [[nodiscard]] std::size_t bytes() const {
        return bytes_;
    }

  private:
    std::size_t capacity_;
    std::size_t bytes_{};
    Bytes newest_;
    Bytes head_;
    std::deque<Bytes> patches_;
};

} // namespace benefactor::state
