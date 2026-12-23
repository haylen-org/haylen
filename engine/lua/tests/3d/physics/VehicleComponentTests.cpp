#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::physics3d {

// Runs the `body3d`, `vehicle3d` and `vehicleWheel3d` components of 3D nodes, the `Vehicle3D` handle and the body of a `body3d` component from Lua on the headless engine.
class VehicleComponent3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        // clang-format off
        fixture.runLua(R"(
            m = require('haylen.math')
            nodes3d = require('haylen.nodes3d')
            physics3d = require('haylen.physics3d')
            nodes = require('haylen.nodes')
            place = nodes.newWorld()
            world = physics3d.world(place)
            floor = world:addBody({type = 'static', shape = physics3d.newBox({1000, 1, 1000}), position = {0, -0.5, 0}, friction = 1})
            tree = nodes3d.tree(place)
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
TEST_F(VehicleComponent3DTest, DrivesAndTurnsACarOfNodes) {
    // clang-format off
    fixture.runLua(R"(
        car = tree:add({name = 'car', position = m.vec3(0, 1, 0)})
        component = car:addComponent('vehicle3d', {size = m.vec3(1.8, 0.6, 4), gearbox = 'automatic'})
        rearTire = {{0, 0}, {0.05, 1.4}, {0.35, 1.2}}
        for index, place in ipairs({{-0.9, -1.4, true}, {0.9, -1.4, true}, {-0.9, 1.4, false}, {0.9, 1.4, false}}) do
            local front = place[3]
            local wheel = car:add({name = 'wheel' .. index, position = m.vec3(place[1], -0.3, place[2]), children = {{name = 'tire'}}})
            wheel:addComponent('vehicleWheel3d', {radius = 0.4, driven = not front, maxSteerAngle = front and 0.5 or 0, lateralFriction = not front and rearTire or nil})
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
    EXPECT_EQ(lua("local rear = car:find('wheel3'):component('vehicleWheel3d'):get('lateralFriction') return string.format('%d %.1f %d', #rear, rear[2].y, #car:find('wheel1'):component('vehicleWheel3d'):get('lateralFriction'))"), "3 1.4 3");
}

// A handle refuses inputs outside their ranges, names the world it lacks, and stops once its component goes away.
TEST_F(VehicleComponent3DTest, RefusesWithSentences) {
    // clang-format off
    fixture.runLua(R"(
        lonelyPlace = nodes.newWorld()
        lonely = nodes3d.tree(lonelyPlace):add({name = 'cart'})
        loose = physics3d.vehicle(lonely:addComponent('vehicle3d'))
        car = tree:add({name = 'car'})
        component = car:addComponent('vehicle3d')
        vehicle = physics3d.vehicle(component)
    )");
    // clang-format on

    EXPECT_NE(lua("vehicle.brake = 2").find("The \"forward\" and \"right\" inputs of a 3D vehicle go from -1 to 1, and its \"brake\" and \"handBrake\" from 0 to 1."), std::string::npos);
    EXPECT_NE(lua("car:addComponent('vehicleWheel3d', {spokes = 3})").find("The \"vehicleWheel3d\" component has no property \"spokes\"."), std::string::npos);
    EXPECT_NE(lua("car:addComponent('vehicleWheel3d', {lateralFriction = 'grippy'})").find("The property \"lateralFriction\" of the \"vehicleWheel3d\" component takes an array."), std::string::npos);
    EXPECT_NE(lua("component:set('drive', 'legs')").find("The property \"drive\" of the \"vehicle3d\" component takes the name of one of its values."), std::string::npos);
    EXPECT_NE(lua("loose.gear = 2").find("The vehicle has not built yet, so it has no gearbox."), std::string::npos);
    EXPECT_NE(lua("physics3d.vehicle(car:addComponent('animator3d'))").find("A vehicle handle needs a component of the type \"vehicle3d\"."), std::string::npos);
    EXPECT_EQ(lua("car:removeComponent('vehicle3d') return tostring(vehicle.valid)"), "false");
}

// A crate of nodes falls onto the floor with its node, its body answers through `physics3d.body` once it built, and its sync takes the names of its directions.
TEST_F(VehicleComponent3DTest, DropsACrateOfNodes) {
    // clang-format off
    fixture.runLua(R"(
        crate = tree:add({name = 'crate', position = m.vec3(0, 3, 0)})
        component = crate:addComponent('body3d', {shape = 'box', size = m.vec3(1, 1, 1), mass = 20})
        before = tostring(physics3d.body(component))
    )");
    // clang-format on

    drive(150);
    EXPECT_EQ(lua("local body = physics3d.body(component) return string.format('%s %.1f %.0f %s %s', before, crate.worldPosition.y, body.mass, body.type, component:get('shape'))"), "nil 0.5 20 dynamic box");
    EXPECT_EQ(lua("local hit = world:raycast(m.ray3d({0, 10, 0}, {0, -1, 0})) return tostring(physics3d.node(hit.body) == crate) .. ' ' .. tostring(physics3d.node(world:raycast(m.ray3d({5, 10, 0}, {0, -1, 0})).body))"), "true nil");
    EXPECT_NE(lua("tree:add({}):addComponent('body3d', {shape = 'cone'})").find("shape"), std::string::npos);
    EXPECT_EQ(lua("return component:get('sync') .. ' ' .. tree:add({}):addComponent('body3d', {type = 'kinematic', sync = 'body'}):get('sync')"), "type body");
    EXPECT_NE(lua("tree:add({}):addComponent('body3d', {sync = 'both'})").find("sync"), std::string::npos);
}

// A listener of the events of a body hears the other body with its node, the contact seen from its own body, and nothing once its connection ended.
TEST_F(VehicleComponent3DTest, TellsWhatItsBodyMeets) {
    // clang-format off
    fixture.runLua(R"(
        plate = tree:add({name = 'plate', position = {0, 2, 0}}):addComponent('body3d', {type = 'static', shape = 'box', size = {4, 1, 4}})
        crate = tree:add({name = 'crate', position = {0, 3.2, 0}}):addComponent('body3d', {shape = 'box'})
        meets, late = {}, 0
        events = physics3d.bodyEvents(crate)
        events:on('contactBegin', function(event)
            local own = event.body == physics3d.body(crate) and event.other == physics3d.body(plate)
            meets[#meets + 1] = string.format('%s %s %s', event.node.name, tostring(own), tostring(event.normal.y < -0.9 and #event.points > 0))
        end)
        events:on('contactBegin', function() late = late + 1 end):disconnect()
    )");
    // clang-format on
    drive(60);

    EXPECT_EQ(lua("return table.concat(meets, ',') .. ' ' .. late .. ' ' .. tostring(events.component == crate)"), "plate true true 0 true");
    EXPECT_NE(lua("events:on('contact', print)").find("unknown value 'contact'"), std::string::npos);
}

} // namespace haylen::lua::physics3d
