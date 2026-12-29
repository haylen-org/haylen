#pragma once

#include "haylen/input/PressSeries.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::input {

// Counts the presses of one button or finger that follow each other quickly in one place, so the second press of a double click counts 2. A press that dragged past the distance of its series, such as a flick that scrolls, starts the count again.
class PressCounter final {
  public:
    // Takes a press that went down at a time in seconds and a place, and returns its count, which is 1 for a press on its own.
    int press(double seconds, math::Vec2 position, const PressSeries::Limits& limits) noexcept;

    // Follows the press while it is down.
    void move(math::Vec2 position) noexcept;

    // The count of the last press, or 0 before the first one.
    [[nodiscard]] int getCount() const noexcept {
        return count;
    }

  private:
    math::Vec2 start;
    float travelSquared = 0.0F;
    double pressed = 0.0;
    int count = 0;
};

} // namespace haylen::input
