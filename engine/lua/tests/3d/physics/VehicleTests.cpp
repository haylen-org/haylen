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

// The tank turns on the spot from rest with its tracks running opposite ways, then drives straight with both running forward.
TEST(PhysicsVehicle3DLuaTest, DrivesATankOnItsTracksAndTurnsItOnTheSpot) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        world = physics3d.newWorld()
        floor = world:addBody({type = 'static', shape = physics3d.newBox({1000, 1, 1000}), position = {0, -0.5, 0}, friction = 1})
        local wheels = {}
        for _, x in ipairs({-1.7, 1.7}) do
            for _, z in ipairs({-2.4, -1.2, 0, 1.2, 2.4}) do
                wheels[#wheels + 1] = {position = {x, -0.5, z}}
            end
        end
        tank = world:addTrackedVehicle({
            shape = physics3d.newBox({3.4, 1, 6.4}),
            position = {0, 1.2, 0},
            wheels = wheels,
            leftTrack = {wheels = {1, 2, 3, 4, 5}, drivenWheel = 5},
            rightTrack = {wheels = {6, 7, 8, 9, 10}, drivenWheel = 10},
        })
        for step = 1, 60 do world:step(1 / 60) end
        tank.forward = 1
        tank.rightRatio = -1
        turned = 0
        for step = 1, 240 do
            world:step(1 / 60)
            turned = turned + tank.body.angularVelocity.y / 60
        end
        tank.rightRatio = 1
        for step = 1, 240 do world:step(1 / 60) end
        local velocity = tank.body.linearVelocity
        speed = math.sqrt(velocity.x * velocity.x + velocity.z * velocity.z)
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("local wheel = tank:wheel(3) return string.format('%s %s %d %s %s', tostring(wheel.contact), tostring(wheel.ground == floor), tank.wheelCount, tostring(speed > 3), tostring(turned < -1))"), "true true 10 true true");
    EXPECT_EQ(fixture.lua("return string.format('%s %s %.0f %.0f %.0f', tostring(tank.gear >= 1), tostring(tank.rpm > 500), tank.forward, tank.leftRatio, tank.rightRatio)"), "true true 1 1 1");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(function() tank.leftRatio = 0 end) return message:match('The \"forward\".*')"), "The \"forward\" input of a 3D tracked vehicle goes from -1 to 1, its \"leftRatio\" and \"rightRatio\" from -1 to 1 without 0, and its \"brake\" from 0 to 1.");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(world.addTrackedVehicle, world, {shape = physics3d.newBox({1, 1, 1}), wheels = {{}}, leftTrack = {wheels = {1}}}) return message:match('A 3D tracked.*')"), "A 3D tracked vehicle needs the options \"leftTrack\" and \"rightTrack\", tables of \"wheels\", the places of the wheels of the track in the list of wheels, and \"drivenWheel\", the place of the wheel that the engine turns, such as {wheels = {1, 2, 3}, drivenWheel = 3}.");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(world.addTrackedVehicle, world, {shape = physics3d.newBox({1, 1, 1}), wheels = {{lateralFriction = 1, spokes = 3}}}) return message:match('Unknown.*')"), "Unknown option \"spokes\".");
    EXPECT_EQ(fixture.lua("tank:destroy() return string.format('%s %d', tostring(tank.valid), world.bodyCount)"), "false 1");
}

} // namespace haylen::lua::physics3d
