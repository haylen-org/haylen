#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <vector>

#include "haylen/input/GamepadButton.hpp"
#include "haylen/input/GamepadMotion.hpp"
#include "haylen/input/GamepadState.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/input/MotionSensor.hpp"
#include "haylen/platform/GamepadLabels.hpp"
#include "haylen/platform/GamepadsClient.hpp"
#include "platform/ContractGamepads.hpp"
#include "platform/GamepadsService.hpp"
#include "support/AllocationTracker.hpp"

namespace haylen::platform {

class GamepadsServiceTest : public ::testing::Test {
  protected:
    using States = std::array<input::GamepadState, input::Input::kMaxGamepads>;

    struct Rumble {
        std::size_t slot = 0;
        float low = 0.0F;
        float high = 0.0F;
        float duration = 0.0F;
    };

    // The controllers of a platform that the test holds, with the motion sensors and the rumbles that the engine asked of them.
    struct Controllers {
        States states{};
        std::optional<input::GamepadMotion::Sensors> motion;
        std::vector<Rumble> rumbles;

        [[nodiscard]] GamepadsService::Functions describe() {
            // clang-format off
            return {
                .poll = [this](std::span<input::GamepadState> read) { std::ranges::copy(states, read.begin()); },
                .motion = [this](input::GamepadMotion::Sensors sensors) { motion = sensors; },
                .rumble = [this](std::size_t slot, const platform::Rumble& rumble) { rumbles.push_back({.slot = slot, .low = rumble.low, .high = rumble.high, .duration = rumble.duration}); }};
            // clang-format on
        }
    };

    // A controller with shapes on its face buttons, a stick and a trigger held, every motion sensor with its readings and a finger on its touchpad.
    [[nodiscard]] static input::GamepadState makeController() {
        input::GamepadState state{.connected = true, .name = "Wireless Controller", .labels = GamepadLabels::Shapes};
        state.buttons[static_cast<std::size_t>(input::GamepadButton::South)] = true;
        state.buttons[static_cast<std::size_t>(input::GamepadButton::DpadRight)] = true;
        state.presses[static_cast<std::size_t>(input::GamepadButton::South)] = 3;
        state.presses[static_cast<std::size_t>(input::GamepadButton::East)] = 1;
        state.axes = {0.5F, -0.25F, 0.0F, 1.0F, 0.0F, 0.75F};
        state.motionSensors.set();
        state.motion.sensors.set(static_cast<std::size_t>(input::MotionSensor::Accelerometer));
        state.motion.sensors.set(static_cast<std::size_t>(input::MotionSensor::Gyroscope));
        state.motion.acceleration = {0.5F, -1.0F, 9.81F};
        state.motion.rotationRate = {0.1F, 0.2F, -0.3F};
        state.motion.attitude = {0.0F, 0.0F, 0.70710677F, 0.70710677F};
        state.touchpad[1] = {.down = true, .touchpad = 1, .position = {0.25F, 0.75F}, .pressure = 0.5F};
        return state;
    }

    static void expectSame(const input::GamepadState& read, const input::GamepadState& expected) {
        EXPECT_EQ(read.connected, expected.connected);
        EXPECT_EQ(read.name, expected.name);
        EXPECT_EQ(read.labels, expected.labels);
        EXPECT_EQ(read.buttons, expected.buttons);
        EXPECT_EQ(read.presses, expected.presses);
        EXPECT_EQ(read.axes, expected.axes);
        EXPECT_EQ(read.motionSensors, expected.motionSensors);
        EXPECT_EQ(read.motion.sensors, expected.motion.sensors);
        EXPECT_EQ(read.motion.acceleration, expected.motion.acceleration);
        EXPECT_EQ(read.motion.rotationRate, expected.motion.rotationRate);
        EXPECT_EQ(read.motion.attitude, expected.motion.attitude);
        for (std::size_t finger = 0; finger < expected.touchpad.size(); ++finger) {
            EXPECT_EQ(read.touchpad[finger].down, expected.touchpad[finger].down);
            EXPECT_EQ(read.touchpad[finger].touchpad, expected.touchpad[finger].touchpad);
            EXPECT_EQ(read.touchpad[finger].position, expected.touchpad[finger].position);
            EXPECT_EQ(read.touchpad[finger].pressure, expected.touchpad[finger].pressure);
        }
    }
};

TEST_F(GamepadsServiceTest, HandsEveryPartOfAControllerThroughTheContract) {
    Controllers controllers;
    controllers.states[2] = makeController();
    GamepadsService service(controllers.describe());
    const GamepadsClient client = service.getClient();
    States read{};

    ContractGamepads::read(client.poll(), read);

    expectSame(read[2], controllers.states[2]);
    EXPECT_FALSE(read[0].connected);
    EXPECT_FALSE(read[7].connected);
}

// A frame whose controllers keep their names reads them without allocating, as every frame of the engine reads them.
TEST_F(GamepadsServiceTest, ReadsTheControllersOfEveryFrameWithoutAllocating) {
    Controllers controllers;
    controllers.states[0] = makeController();
    controllers.states[1] = makeController();
    GamepadsService service(controllers.describe());
    const GamepadsClient client = service.getClient();
    States read{};
    ContractGamepads::read(client.poll(), read);

    controllers.states[0].axes[0] = -1.0F;
    const test::AllocationTracker tracker;
    for (int frame = 0; frame < 30; ++frame) {
        ContractGamepads::read(client.poll(), read);
    }

    EXPECT_EQ(tracker.getTotal(), 0U);
    EXPECT_EQ(read[0].axes[0], -1.0F);
}

TEST_F(GamepadsServiceTest, HandsTheMotionAndTheRumbleThroughTheContract) {
    Controllers controllers;
    GamepadsService service(controllers.describe());
    const GamepadsClient client = service.getClient();
    input::GamepadMotion::Sensors sensors;
    sensors.set(static_cast<std::size_t>(input::MotionSensor::Gyroscope));

    client.setMotion(ContractGamepads::write(sensors));
    client.rumble(3, {.low = 0.25F, .high = 1.0F, .duration = 0.5F});

    ASSERT_TRUE(controllers.motion);
    EXPECT_EQ(*controllers.motion, sensors);
    ASSERT_EQ(controllers.rumbles.size(), 1U);
    EXPECT_EQ(controllers.rumbles.front().slot, 3U);
    EXPECT_EQ(controllers.rumbles.front().low, 0.25F);
    EXPECT_EQ(controllers.rumbles.front().high, 1.0F);
    EXPECT_EQ(controllers.rumbles.front().duration, 0.5F);
}

// A platform without gamepads empties every slot, so a controller that the engine read before disconnects.
TEST_F(GamepadsServiceTest, ReadsNoControllerOnAPlatformWithoutGamepads) {
    const GamepadsClient client;
    States read{};
    read[4] = makeController();

    ContractGamepads::read(client.poll(), read);

    EXPECT_FALSE(read[4].connected);
    EXPECT_TRUE(read[4].name.empty());
    EXPECT_TRUE(read[4].motionSensors.none());
    EXPECT_THROW(client.rumble(4, {.low = 1.0F, .high = 1.0F, .duration = 1.0F}), core::ContractError);
}

} // namespace haylen::platform
