#pragma once

#include <gtest/gtest.h>

#include <cmath>
#include <initializer_list>
#include <numbers>

#include "haylen/input/GamepadMotion.hpp"
#include "haylen/input/GamepadState.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::input {

// Drives the motion sensors of gamepads through the headless platform, which records the sensors that run and takes gamepads with the readings that tests give them.
class GamepadMotionFixture : public ::testing::Test {
  protected:
    [[nodiscard]] static GamepadMotion::Sensors makeSensors(std::initializer_list<MotionSensor> list) {
        GamepadMotion::Sensors sensors;
        for (const MotionSensor sensor : list) {
            sensors.set(static_cast<std::size_t>(sensor));
        }

        return sensors;
    }

    // A connected gamepad whose accelerometer reads it lying still, leaning from flat by the angles in degrees, the far side down by `pitch` and then the right side down by `roll`.
    [[nodiscard]] static GamepadState makeLeaning(float roll, float pitch) {
        const float right = roll * std::numbers::pi_v<float> / 180.0F;
        const float far = pitch * std::numbers::pi_v<float> / 180.0F;
        GamepadState gamepad;
        gamepad.connected = true;
        gamepad.motionSensors = makeSensors({MotionSensor::Accelerometer});
        gamepad.motion.sensors = gamepad.motionSensors;
        gamepad.motion.acceleration = {-std::sin(right) * std::cos(far) * math::Math::kStandardGravity, -std::sin(far) * math::Math::kStandardGravity, std::cos(right) * std::cos(far) * math::Math::kStandardGravity};
        return gamepad;
    }
};

} // namespace haylen::input
