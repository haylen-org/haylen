#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <initializer_list>
#include <numbers>
#include <optional>
#include <stdexcept>

#include "haylen/input/ActionMap.hpp"
#include "haylen/input/GamepadMotion.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/input/VirtualInput.hpp"
#include "haylen/platform/Event.hpp"
#include "input/GamepadMotionFixture.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::input {

class GamepadMotionTest : public GamepadMotionFixture {};

TEST_F(GamepadMotionTest, RunWhatEveryRequestWantsAndStopWithTheLast) {
    test::EngineFixture fixture;
    fixture.frames(1);
    EXPECT_TRUE(fixture.device().getGamepadMotion().none());

    GamepadMotion& motion = fixture.engine().getService<GamepadMotion>();
    const std::uint64_t tilt = motion.start(makeSensors({MotionSensor::Accelerometer}), {});
    const std::uint64_t aim = motion.start(makeSensors({MotionSensor::Gyroscope}), {});
    EXPECT_TRUE(motion.isRunning(tilt));
    fixture.frames(1);
    EXPECT_EQ(fixture.device().getGamepadMotion(), makeSensors({MotionSensor::Accelerometer, MotionSensor::Gyroscope}));

    motion.stop(aim);
    fixture.frames(1);
    EXPECT_FALSE(motion.isRunning(aim));
    EXPECT_EQ(fixture.device().getGamepadMotion(), makeSensors({MotionSensor::Accelerometer}));

    motion.stop(tilt);
    fixture.frames(1);
    EXPECT_TRUE(fixture.device().getGamepadMotion().none());
    EXPECT_THROW(motion.start({}, {}), std::invalid_argument);
}

TEST_F(GamepadMotionTest, StopInTheBackgroundAndRunAgainInFront) {
    test::EngineFixture fixture;
    fixture.engine().getService<GamepadMotion>().start(makeSensors({MotionSensor::Accelerometer}), {});
    fixture.frames(1);
    EXPECT_EQ(fixture.device().getGamepadMotion(), makeSensors({MotionSensor::Accelerometer}));

    fixture.engine().handleEvent({.type = platform::Event::Type::Suspended});
    fixture.frames(1);
    EXPECT_TRUE(fixture.device().getGamepadMotion().none());

    fixture.engine().handleEvent({.type = platform::Event::Type::Resumed});
    fixture.frames(1);
    EXPECT_EQ(fixture.device().getGamepadMotion(), makeSensors({MotionSensor::Accelerometer}));
}

TEST_F(GamepadMotionTest, StopWhatRunsWhenTheAppEnds) {
    test::EngineFixture fixture;
    fixture.engine().getService<GamepadMotion>().start(makeSensors({MotionSensor::Gyroscope}), {});
    fixture.frames(1);
    EXPECT_TRUE(fixture.device().getGamepadMotion().any());

    fixture.restart();
    EXPECT_TRUE(fixture.device().getGamepadMotion().none());
}

TEST_F(GamepadMotionTest, MeasureTheTiltOfAGamepadAndClearItsTouchpadsWhenItGoes) {
    Input input;
    EXPECT_EQ(input.getGamepadTilt(0), math::Vec2{});

    // The right side down rolls a ball to the right, and the far side down rolls it up the screen.
    GamepadState gamepad = makeLeaning(30.0F, 0.0F);
    gamepad.touchpad[0] = {.down = true, .position = {0.25F, 0.75F}, .pressure = 0.5F};
    input.updateGamepads(std::array<GamepadState, 1>{gamepad});
    EXPECT_NEAR(input.getGamepadTilt(0).x, 0.5F, 1.0e-5F);
    EXPECT_NEAR(input.getGamepadTilt(0).y, 0.0F, 1.0e-5F);
    EXPECT_TRUE(input.getGamepad(0).touchpad[0].down);
    EXPECT_EQ(input.getGamepadTilt(Input::kMaxGamepads), math::Vec2{});

    input.updateGamepads(std::array<GamepadState, 1>{makeLeaning(0.0F, 30.0F)});
    EXPECT_NEAR(input.getGamepadTilt(0).y, -0.5F, 1.0e-5F);

    input.updateGamepads({});
    EXPECT_FALSE(input.getGamepad(0).touchpad[0].down);
    EXPECT_EQ(input.getGamepadTilt(0), math::Vec2{});
}

TEST_F(GamepadMotionTest, ReadTheTiltAsBindingsOfTheActionMap) {
    for (const char* text : {"tilt:x+", "tilt:y-", "stick:tilt"}) {
        const std::optional<ActionMap::Binding> binding = ActionMap::Binding::parse(text);
        ASSERT_TRUE(binding.has_value()) << text;
        EXPECT_EQ(binding->toString(), text);
    }

    for (const char* text : {"tilt:z+", "tilt:x", "tilt:xy+", "stick:middle"}) {
        EXPECT_FALSE(ActionMap::Binding::parse(text).has_value()) << text;
    }

    ActionMap map;
    // clang-format off
    map.load(core::Json::parse(R"({"actions": [
        {"name": "steer", "type": "axis", "positive": ["tilt:x+"], "negative": ["tilt:x-"]},
        {"name": "roll", "type": "vector", "bindings": ["stick:tilt"]},
        {"name": "dive", "type": "button", "bindings": ["tilt:y+"]}
    ]})"));
    // clang-format on
    Input input;
    const VirtualInput virtualInput;
    input.updateGamepads(std::array<GamepadState, 2>{makeLeaning(-30.0F, 0.0F), makeLeaning(10.0F, 0.0F)});
    map.update(input, virtualInput, false);
    EXPECT_NEAR(map.getValue("steer"), -0.5F, 1.0e-5F);
    EXPECT_NEAR(map.getVector("roll").x, -0.5F, 1.0e-5F);
    EXPECT_FALSE(map.isDown("dive"));

    input.updateGamepads(std::array<GamepadState, 1>{makeLeaning(0.0F, -60.0F)});
    map.update(input, virtualInput, false);
    EXPECT_TRUE(map.isDown("dive"));

    // A map of one gamepad reads that gamepad alone, and a map of none reads no tilt.
    input.updateGamepads(std::array<GamepadState, 2>{makeLeaning(-30.0F, 0.0F), makeLeaning(10.0F, 0.0F)});
    map.setDevices({.gamepads = ActionMap::Devices::Gamepads::One, .gamepad = 1});
    map.update(input, virtualInput, false);
    EXPECT_NEAR(map.getValue("steer"), std::sin(10.0F * std::numbers::pi_v<float> / 180.0F), 1.0e-5F);

    map.setDevices({.gamepads = ActionMap::Devices::Gamepads::None});
    map.update(input, virtualInput, false);
    EXPECT_FLOAT_EQ(map.getValue("steer"), 0.0F);
}

} // namespace haylen::input
