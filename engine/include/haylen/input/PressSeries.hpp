#pragma once

#include "haylen/math/Vec2.hpp"

namespace haylen::input {

// How close two presses in a row follow each other to count as one series, such as the two of a double click or a double tap, for a finger and for a mouse. A finger lands farther from where it pressed before, while a mouse stays in its place and people take longer between its clicks. The gestures, the UI and the pointers of 3D all count by these limits.
struct PressSeries {
    // The longest time between two presses in seconds and the longest distance, in the units that the pointer reports.
    struct Limits {
        float interval = 0.0F;
        float distance = 0.0F;

        [[nodiscard]] bool joins(double elapsed, math::Vec2 way) const noexcept {
            return elapsed <= static_cast<double>(interval) && way.getLengthSquared() <= distance * distance;
        }
    };

    static constexpr Limits kFinger{.interval = 0.35F, .distance = 48.0F};

    // The interval that desktops start with, which acts where the system of the person tells none.
    static constexpr Limits kMouse{.interval = 0.5F, .distance = 6.0F};

    Limits finger = kFinger;
    Limits mouse = kMouse;

    [[nodiscard]] const Limits& get(bool fingerLike) const noexcept {
        return fingerLike ? finger : mouse;
    }
};

} // namespace haylen::input
