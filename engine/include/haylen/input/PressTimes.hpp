#pragma once

#include "haylen/input/PressSeries.hpp"

namespace haylen::input {

// The times of a press that the system tells, in seconds: the longest between two clicks of the mouse and between two taps of a finger that count as one series, and how long a press rests before it is a long press. The defaults act where the system tells none.
struct PressTimes {
    static constexpr float kLongPress = 0.5F;

    float doubleClickInterval = PressSeries::kMouse.interval;
    float doubleTapInterval = PressSeries::kFinger.interval;
    float longPressDuration = kLongPress;
};

} // namespace haylen::input
