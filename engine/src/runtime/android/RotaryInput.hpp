#pragma once

#include <game-activity/GameActivity.h>

namespace haylen::platform::android {

// The rotary input of a watch, the crown or the bezel, which Android reports as scroll motion events of a rotary encoder.
class RotaryInput final {
  public:
    // GameActivity copies the scroll axis of motion events only once it is enabled.
    static void enableAxes();

    // Turns a scroll of a rotary encoder into a turn in steps of the device, positive clockwise, and returns whether it was one. It runs on the frame thread.
    static bool handleEvent(const GameActivityMotionEvent& event);
};

} // namespace haylen::platform::android
