#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::physics3d {

// Runs the `vehicle` and `vehicleWheel` components of 3D nodes and their `Vehicle3D` handle from Lua on the headless engine.
class VehicleComponentLuaTest : public ::testing::Test {
  protected:
    void SetUp() override {
        // clang-format off
        fixture.runLua(R"(
            m = require('haylen.math')
            nodes3d = require('haylen.nodes3d')
            physics3d = require('haylen.physics3d')
            world = physics3d.newWorld()
            floor = world:addBody({type = 'static', shape = physics3d.newBox({1000, 1, 1000}), position = {0, -0.5, 0}, friction = 1})
            tree = nodes3d.newTree()
            physics3d.attachTree(tree, world)
        )");
        // clang-format on
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    void drive(int steps) {
        for (int step = 0; step < steps; ++step) {
            fixture.runLua("world:step(1 / 60)");
            fixture.frames(1);
        }
    }

    test::LuaFixture fixture;
};

// A car of nodes builds its chassis and wheels from its children, drives forward, steers its front wheels, turns, and poses the models under its wheels.
TEST_F(VehicleComponentLuaTest, DrivesAndTurnsACarOfNodes) {
    // clang-format off
    fixture.runLua(R"(
        car = tree:add({name = 'car', position = m.vec3(0, 1, 0)})
        component = car:addComponent('vehicle', {size = m.vec3(1.8, 0.6, 4), gearbox = 'automatic'})
        rearTire = {{0, 0}, {0.05, 1.4}, {0.35, 1.2}}
        for index, place in ipairs({{-0.9, -1.4, true}, {0.9, -1.4, true}, {-0.9, 1.4, false}, {0.9, 1.4, false}}) do
            local front = place[3]
            local wheel = car:add({name = 'wheel' .. index, position = m.vec3(place[1], -0.3, place[2]), children = {{name = 'tire'}}})
            wheel:addComponent('vehicleWheel', {radius = 0.4, driven = not front, maxSteerAngle = front and 0.5 or 0, lateralFriction = not front and rearTire or nil})
        end
        vehicle = physics3d.vehicle(component)
    )");
    // clang-format on
    EXPECT_EQ(lua("return string.format('%s %s %d', tostring(vehicle.valid), tostring(vehicle.built), vehicle.wheelCount)"), "true false 0");

    drive(60);
    EXPECT_EQ(lua("return string.format('%s %d %s', tostring(vehicle.built), vehicle.wheelCount, tostring(vehicle:wheel(1).contact))"), "true 4 true");

    fixture.runLua("vehicle.forward = 1");
    drive(120);
    EXPECT_EQ(lua("return string.format('%s %s %s', tostring(car.worldPosition.z < -5), tostring(vehicle.gear >= 1), tostring(-vehicle.body.linearVelocity.z > 5))"), "true true true");

    fixture.runLua("vehicle.right = 1 heading = car.worldRotation:rotate(m.vec3(0, 0, -1))");
    drive(60);
    EXPECT_EQ(lua("local facing = car.worldRotation:rotate(m.vec3(0, 0, -1)) return string.format('%s %s %.0f', tostring(facing.x > heading.x + 0.2), tostring(math.abs(car:find('wheel1/tire').rotation.y) > 0.05), vehicle.right)"), "true true 1");
    EXPECT_EQ(lua("return string.format('%s %s', tostring(car.worldRotation:rotate(m.vec3(0, 1, 0)).y > 0.9), tostring(component:get('gearbox')))"), "true automatic");
    EXPECT_EQ(lua("local rear = car:find('wheel3'):component('vehicleWheel'):get('lateralFriction') return string.format('%d %.1f %s', #rear, rear[2][2], tostring(car:find('wheel1'):component('vehicleWheel'):get('lateralFriction')))"), "3 1.4 nil");

    // The friction takes a curve or one number, so the type registry describes it as a property of any kind.
    EXPECT_EQ(lua("for _, property in ipairs(require('haylen.types').describe('VehicleWheelComponent3D').properties) do if property.name == 'lateralFriction' then return property.kind .. ' ' .. tostring(property.serialize) end end"), "any true");
}

// A handle refuses inputs outside their ranges, names the world it lacks, and stops once its component goes away.
TEST_F(VehicleComponentLuaTest, RefusesWithSentences) {
    // clang-format off
    fixture.runLua(R"(
        lonely = nodes3d.newTree():add({name = 'cart'})
        loose = physics3d.vehicle(lonely:addComponent('vehicle'))
        car = tree:add({name = 'car'})
        component = car:addComponent('vehicle')
        vehicle = physics3d.vehicle(component)
    )");
    // clang-format on

    EXPECT_NE(lua("vehicle.brake = 2").find("The \"forward\" and \"right\" inputs of a 3D vehicle go from -1 to 1, and its \"brake\" and \"handBrake\" from 0 to 1."), std::string::npos);
    EXPECT_NE(lua("car:addComponent('vehicleWheel', {spokes = 3})").find("The \"vehicleWheel\" component has no property \"spokes\"."), std::string::npos);
    EXPECT_NE(lua("car:addComponent('vehicleWheel', {lateralFriction = 'grippy'})").find("The \"vehicleWheel\" component property \"lateralFriction\" takes a curve of {slip, friction} points for a tire, one number for a wheel of a track, or nil for the friction of a road tire or of a track."), std::string::npos);
    EXPECT_NE(lua("component:set('drive', 'legs')").find("The property \"drive\" of \"VehicleComponent3D\" has no value named \"legs\"."), std::string::npos);
    EXPECT_NE(lua("loose.gear = 2").find("The vehicle has not built yet, so it has no gearbox."), std::string::npos);
    EXPECT_NE(lua("physics3d.vehicle(car:addComponent('animator'))").find("A vehicle handle needs a component of the type \"vehicle\"."), std::string::npos);
    EXPECT_EQ(lua("car:removeComponent('vehicle') return tostring(vehicle.valid)"), "false");
}

} // namespace haylen::lua::physics3d
