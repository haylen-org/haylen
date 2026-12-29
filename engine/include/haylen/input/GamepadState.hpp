#pragma once

#include <array>
#include <bitset>
#include <cstdint>
#include <string>

#include "haylen/input/Controls.hpp"
#include "haylen/input/MotionState.hpp"
#include "haylen/input/TouchpadFinger.hpp"
#include "haylen/platform/GamepadLabels.hpp"

namespace haylen::input {

// The raw state of one gamepad as the platform reports it, before the dead zone applies, with the motion sensors it has, the readings of those that run, which run only while the app asks for them, and the fingers on its touchpads.
struct GamepadState {
    bool connected = false;
    std::string name{};
    platform::GamepadLabels labels = platform::GamepadLabels::Unknown;
    // The USB ids of the maker and the product, 0 where the system of the gamepad reports none.
    std::uint16_t vendor = 0;
    std::uint16_t product = 0;
    std::array<bool, Controls::kGamepadButtonCount> buttons{};
    // How many times each button went down since the gamepad connected, so a press that also ended before the state was read still counts. It stays 0 where the platform counts none, and a press is then a button that is down and was up.
    std::array<std::uint32_t, Controls::kGamepadButtonCount> presses{};
    std::array<float, Controls::kGamepadAxisCount> axes{};
    std::bitset<Controls::kMotionSensorCount> motionSensors{};
    MotionState motion{};
    std::array<TouchpadFinger, Controls::kTouchpadFingerCount> touchpad{};
};

} // namespace haylen::input
