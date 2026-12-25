#include <gtest/gtest.h>

#include <initializer_list>
#include <string>

#include "input/GamepadMotionFixture.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::input {

class GamepadMotionTest : public haylen::input::GamepadMotionFixture {};

TEST_F(GamepadMotionTest, StartFromLuaAndStopWithTheOwner) {
    test::LuaFixture fixture;
    fixture.runLua("input = require('haylen.input') owner = {} request = input.startGamepadMotion({sensors = {'accelerometer', 'gyroscope'}, owner = owner})");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return tostring(request.running) .. ' ' .. table.concat(request.sensors, ',')"), "true accelerometer,gyroscope");
    EXPECT_EQ(fixture.device().getGamepadMotion(), makeSensors({haylen::input::MotionSensor::Accelerometer, haylen::input::MotionSensor::Gyroscope}));

    fixture.runLua("owner = nil collectgarbage() collectgarbage()");
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.device().getGamepadMotion().none(); }));
    EXPECT_EQ(fixture.lua("return tostring(request.running)"), "false");

    fixture.runLua("request = input.startGamepadMotion()");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return table.concat(request.sensors, ',')"), "accelerometer");
    fixture.runLua("request:stop()");
    fixture.frames(1);
    EXPECT_TRUE(fixture.device().getGamepadMotion().none());

    EXPECT_NE(fixture.lua("input.startGamepadMotion({sensors = {'compass'}})").find("compass"), std::string::npos);
    EXPECT_NE(fixture.lua("input.startGamepadMotion({sensors = {}})").find("The motion of gamepads needs at least one sensor, such as \"accelerometer\"."), std::string::npos);
    EXPECT_NE(fixture.lua("input.startGamepadMotion({rate = 60})").find("Unknown option \"rate\"."), std::string::npos);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

TEST_F(GamepadMotionTest, ReadTheMotionAndTouchpadsOfGamepadsFromLua) {
    test::LuaFixture fixture;
    haylen::input::GamepadState gamepad = makeLeaning(30.0F, 0.0F);
    gamepad.motionSensors.set(static_cast<std::size_t>(haylen::input::MotionSensor::Gyroscope));
    gamepad.motion.sensors.set(static_cast<std::size_t>(haylen::input::MotionSensor::Gyroscope));
    gamepad.motion.rotationRate = {1.0F, 2.0F, 3.0F};
    gamepad.touchpad[1] = {.down = true, .touchpad = 0, .position = {0.25F, 0.5F}, .pressure = 0.75F};
    fixture.device().setGamepad(1, gamepad);
    fixture.frames(1);

    fixture.runLua("input = require('haylen.input')");
    EXPECT_EQ(fixture.lua("return table.concat(input.gamepadSensors(2), ',') .. ' ' .. #input.gamepadSensors(1)"), "accelerometer,gyroscope 0");
    EXPECT_EQ(fixture.lua("local x, y, z = input.gamepadRotationRate(2) return x .. ' ' .. y .. ' ' .. z"), "1.0 2.0 3.0");
    EXPECT_EQ(fixture.lua("local x = input.gamepadTilt(2) return string.format('%.2f', x)"), "0.50");
    EXPECT_EQ(fixture.lua("local _, _, _, w = input.gamepadAttitude(2) return w"), "1.0");
    EXPECT_EQ(fixture.lua("local _, _, z = input.gamepadAcceleration(2) return string.format('%.2f', z)"), "8.49");
    EXPECT_EQ(fixture.lua("local list = input.gamepadTouches(2) local finger = list[1] return #list .. ' ' .. finger.finger .. ' ' .. finger.touchpad .. ' ' .. finger.x .. ' ' .. finger.y .. ' ' .. finger.pressure"), "1 2 1 0.25 0.5 0.75");

    fixture.device().setGamepad(1, {});
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return #input.gamepadTouches(2)"), "0");
}

} // namespace haylen::lua::input
