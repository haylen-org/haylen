#pragma once

#include <cstddef>

#include "haylen/input/GamepadAxis.hpp"
#include "haylen/input/GamepadButton.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/input/MotionSensor.hpp"
#include "haylen/input/MouseButton.hpp"

namespace haylen::input {

// The counts of the keys, mouse buttons, gamepad buttons, gamepad axes and motion sensors that input tracks, whose names, such as `leftShift`, `middle`, `south`, `leftX` and `gyroscope`, come from the `core::EnumNames` of each enum.
class Controls final {
  public:
    static constexpr std::size_t kKeyCount = 349;
    static constexpr std::size_t kMouseButtonCount = 3;
    static constexpr std::size_t kGamepadButtonCount = 15;
    static constexpr std::size_t kGamepadAxisCount = 6;
    static constexpr std::size_t kMotionSensorCount = 3;
    // The fingers that the touchpads of one gamepad report at once, across all its touchpads.
    static constexpr std::size_t kTouchpadFingerCount = 4;
};

} // namespace haylen::input
