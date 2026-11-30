#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::physics3d {

TEST(PhysicsVehicle3DLuaTest, DrivesACarAndReportsItsWheels) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        world = physics3d.newWorld()
        floor = world:addBody({type = 'static', shape = physics3d.newBox({1000, 1, 1000}), position = {0, -0.5, 0}, friction = 1})
        car = world:addWheeledVehicle({
            shape = physics3d.newBox({1.8, 0.6, 4}),
            position = {0, 1, 0},
            centerOfMass = {0, -0.3, 0},
            wheels = {
                {position = {-0.9, -0.3, -1.4}, maxSteerAngle = 0.5},
                {position = {0.9, -0.3, -1.4}, maxSteerAngle = 0.5},
                {position = {-0.9, -0.3, 1.4}, maxSteerAngle = 0},
                {position = {0.9, -0.3, 1.4}, maxSteerAngle = 0},
            },
            differentials = {{leftWheel = 1, rightWheel = 2}},
            antiRollBars = {{leftWheel = 1, rightWheel = 2}, {leftWheel = 3, rightWheel = 4}},
            gearbox = {mode = 'automatic'},
            engine = {maxTorque = 500},
        })
        for step = 1, 60 do world:step(1 / 60) end
        car.forward = 1
        for step = 1, 180 do world:step(1 / 60) end
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("local wheel = car:wheel(1) return string.format('%s %s %d %s', tostring(wheel.contact), tostring(wheel.ground == floor), car.wheelCount, tostring(-car.body.linearVelocity.z > 8))"), "true true 4 true");
    EXPECT_EQ(fixture.lua("return string.format('%s %s %.0f', tostring(car.gear >= 1), tostring(car.rpm > 1000), car.forward)"), "true true 1");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(function() car.brake = 2 end) return message:match('The \"forward\".*')"), "The \"forward\" and \"right\" inputs of a 3D vehicle go from -1 to 1, and its \"brake\" and \"handBrake\" from 0 to 1.");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(world.addWheeledVehicle, world, {shape = physics3d.newBox({1, 1, 1}), wheels = {{spokes = 3}}}) return message:match('Unknown.*')"), "Unknown option \"spokes\".");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(world.addWheeledVehicle, world, {shape = physics3d.newBox({1, 1, 1})}) return message:match('A 3D vehicle.*')"), "A 3D vehicle needs the option \"wheels\", a list of wheel tables such as {position = {0.8, -0.2, -1.4}}.");
    EXPECT_EQ(fixture.lua("car:destroy() return tostring(car.valid)"), "false");
}

} // namespace haylen::lua::physics3d
