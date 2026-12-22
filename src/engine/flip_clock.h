/* flip_clock.h — when the display will next put a picture up.
 *
 * The picture's schedule belongs to the display and the game's to the pacer
 * (frame_pacer.h). This is the display's half. Pictures queue for the display and
 * none is dropped, so one started a refresh before its flip, every refresh, is
 * shown for exactly one refresh wherever in the interval the real flip falls. It
 * knows no host clock, so the rule can be tested without waiting. See docs/plans/0043. */
#ifndef BENEFACTOR_ENGINE_FLIP_CLOCK_H
#define BENEFACTOR_ENGINE_FLIP_CLOCK_H

#include <cstdint>

namespace benefactor::engine {

class FlipClock {
  public:
    using Nanoseconds = std::uint64_t;

    /* The display's refresh interval. A change starts the phase again. */
    void set_refresh(Nanoseconds refresh) noexcept;
    [[nodiscard]] Nanoseconds refresh() const noexcept {
        return refresh_;
    }

    /* The first flip a picture started at `now` can still make, never one that
     * already has its picture. */
    [[nodiscard]] Nanoseconds next(Nanoseconds now) const noexcept;

    /* When to start the picture for `flip`: no earlier, or the wait for the
     * display becomes a delay the player feels. */
    [[nodiscard]] Nanoseconds begin(Nanoseconds flip) const noexcept {
        return flip > refresh_ ? flip - refresh_ : 0;
    }

    /* The picture for `flip` was handed over at `returned`. A present that came
     * back only after that flip was held up by a full queue: the display is
     * behind the prediction, which moves back to it. */
    void presented(Nanoseconds flip, Nanoseconds returned) noexcept;

    /* Flips that had a picture, and flips that went by without one. */
    [[nodiscard]] std::uint64_t shown() const noexcept {
        return shown_;
    }
    [[nodiscard]] std::uint64_t missed() const noexcept {
        return missed_;
    }
    void forget_measurements() noexcept;

  private:
    [[nodiscard]] Nanoseconds lead() const noexcept;

    Nanoseconds refresh_ = 0;
    Nanoseconds last_ = 0; /* the newest flip that has a picture; 0 = none yet */
    std::uint64_t shown_ = 0;
    std::uint64_t missed_ = 0;
};

} // namespace benefactor::engine

#endif /* BENEFACTOR_ENGINE_FLIP_CLOCK_H */
