#pragma once

#import <GameController/GameController.h>

#include <memory>

#include "haylen/input/GamepadState.hpp"
#include "runtime/GamepadPresses.hpp"

namespace haylen::platform::apple {

// The Siri Remote of the Apple TV read as a gamepad. A swipe on its touch surface moves the left stick and, past half its travel, presses the directional pad, a click of the surface presses south and play and pause presses west. Its Menu button stays the back button of the platform.
class Remote final {
  public:
    // Follows every change of the buttons and the touch surface, which arrive on the main thread between two frames, for as long as the remote stays connected.
    static void watch(GCMicroGamepad* remote, const std::shared_ptr<GamepadPresses>& buttons);

    static void read(GCMicroGamepad* remote, input::GamepadState& state);

  private:
    // Presses the directions of the touch surface, which reports how far the finger moved since it landed, with up as positive.
    static void swipe(GamepadPresses& buttons, float x, float y);

    static constexpr float kPressThreshold = 0.5F;
};

} // namespace haylen::platform::apple
