#include <gtest/gtest.h>

#include <array>
#include <optional>
#include <string>

#include "haylen/3d/physics/Backend3DClient.hpp"
#include "haylen/3d/physics/Shapes3DClient.hpp"
#include "haylen/3d/physics/Vehicles3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPhysics3D.h"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/lua/RegisteredObjects.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::physics3d {

TEST(PhysicsVehicle3DTest, DrivesACarAndReportsItsWheels) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        nodes = require('haylen.nodes')
        place = nodes.newWorld()
        world = physics3d.world(place)
        floor = world:addBody({type = 'static', shape = physics3d.newBox({1000, 1, 1000}), position = {0, -0.5, 0}, friction = 1})
        car = world:addWheeledVehicle({
            shape = physics3d.newBox({1.8, 0.6, 4}),
            position = {0, 1, 0},
            centerOfMass = {0, -0.3, 0},
            wheels = {
                {position = {-0.9, -0.3, -1.4}, maxSteerAngle = 0.5},
                {position = {0.9, -0.3, -1.4}, maxSteerAngle = 0.5},
                {position = {-0.9, -0.3, 1.4}, maxSteerAngle = 0, lateralFriction = {{0, 0}, {0.05, 1.4}, {0.35, 1.2}}},
                {position = {0.9, -0.3, 1.4}, maxSteerAngle = 0, longitudinalFriction = {{0, 0}, {0.06, 1.2}, {0.2, 1}}},
            },
            differentials = {{leftWheel = 1, rightWheel = 2}},
            antiRollBars = {{leftWheel = 1, rightWheel = 2}, {leftWheel = 3, rightWheel = 4}},
            gearbox = {mode = 'automatic'},
            engine = {maxTorque = 500},
            steeringSpeed = 3,
            highSpeedLock = 0.5,
            highSpeed = 20,
            tractionControl = 0.5,
        })
        for step = 1, 60 do world:step(1 / 60) end
        car.right = 1
        world:step(1 / 60)
        eased = car.steering
        car.right = 0
        for step = 1, 10 do world:step(1 / 60) end
        car.forward = 1
        for step = 1, 180 do world:step(1 / 60) end
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("local wheel = car:wheel(1) return string.format('%s %s %d %s', tostring(wheel.contact), tostring(wheel.ground == floor), car.wheelCount, tostring(-car.body.linearVelocity.z > 8))"), "true true 4 true");
    EXPECT_EQ(fixture.lua("return string.format('%s %s %.0f', tostring(car.gear >= 1), tostring(car.rpm > 1000), car.forward)"), "true true 1");
    EXPECT_EQ(fixture.lua("return string.format('%.2f %.2f', eased, car.steering)"), "0.10 0.00");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(world.addWheeledVehicle, world, {shape = physics3d.newBox({1, 1, 1}), wheels = {{}}, differentials = {{leftWheel = 1, rightWheel = false}}, highSpeedLock = 2}) return message:match('The \"steering.*')"), "The \"steeringSpeed\" and \"highSpeed\" of a 3D vehicle must be finite numbers above zero, and its \"highSpeedLock\" a share from 0 to 1.");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(world.addWheeledVehicle, world, {shape = physics3d.newBox({1, 1, 1}), wheels = {{}}, differentials = {{leftWheel = 1, rightWheel = false}}, tractionControl = 2}) return message:match('The \"traction.*')"), "The \"tractionControl\" of a 3D vehicle must be a share from 0, off, to 1, whole.");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(function() car.brake = 2 end) return message:match('The \"forward\".*')"), "The \"forward\" and \"right\" inputs of a 3D vehicle go from -1 to 1, and its \"brake\" and \"handBrake\" from 0 to 1.");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(world.addWheeledVehicle, world, {shape = physics3d.newBox({1, 1, 1}), wheels = {{spokes = 3}}}) return message:match('Unknown.*')"), "Unknown option \"spokes\".");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(world.addWheeledVehicle, world, {shape = physics3d.newBox({1, 1, 1}), wheels = {{lateralFriction = {{0.1, 1}, {0.05, 1.2}}}}}) return message:match('The \"long.*')"), "The \"longitudinalFriction\" and \"lateralFriction\" of a wheel of a 3D vehicle are curves of at least one point, each a slip and a friction of zero or more, whose slips grow from each point to the next.");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(world.addWheeledVehicle, world, {shape = physics3d.newBox({1, 1, 1})}) return message:match('A 3D vehicle.*')"), "A 3D vehicle needs the option \"wheels\", a list of wheel tables such as {position = {0.8, -0.2, -1.4}}.");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(world.addWheeledVehicle, world, {shape = physics3d.newBox({1, 1, 1}), wheels = {{}, {position = {1, 0, 0}}}}) return message:match('A 3D vehicle.*')"), "A 3D vehicle needs at least one differential, each with a \"ratio\" above zero, a \"leftRightSplit\" from 0 to 1, a \"limitedSlipRatio\" above 1 and an \"engineTorqueRatio\" of zero or more, and the \"engineTorqueRatio\" values of its differentials, their shares of the engine, must add up to 1.");
    EXPECT_EQ(fixture.lua("car:destroy() return tostring(car.valid)"), "false");
}

// The tank turns on the spot from rest with its tracks running opposite ways, then drives straight with both running forward.
TEST(PhysicsVehicle3DTest, DrivesATankOnItsTracksAndTurnsItOnTheSpot) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        nodes = require('haylen.nodes')
        place = nodes.newWorld()
        world = physics3d.world(place)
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

TEST(PhysicsVehicle3DTest, SailsABoatOnWater) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        nodes = require('haylen.nodes')
        place = nodes.newWorld()
        world = physics3d.world(place)
        lake = world:addForceField({kind = 'buoyancy', position = {0, -5, 0}, size = {400, 10, 400}, linearDrag = 0.5, angularDrag = 0.05})
        hull = world:addBody({shape = physics3d.newBox({2, 1, 5}, {density = 300}), position = {0, 0.5, 0}})
        boat = world:addBoat({body = hull, water = lake, thrustPoint = {0, -0.4, 2.4}, maxThrust = 12000})
        for step = 1, 120 do world:step(1 / 60) end
        boat.forward = 1
        for step = 1, 300 do world:step(1 / 60) end
        speed = -hull.linearVelocity.z
        boat.right = 1
        turned = 0
        for step = 1, 180 do
            world:step(1 / 60)
            turned = turned + hull.angularVelocity.y / 60
        end
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return string.format('%s %s %s %s %s', tostring(boat.inWater), tostring(speed > 2), tostring(turned < -0.5), tostring(boat.body == hull), tostring(boat.water == lake))"), "true true true true true");
    EXPECT_EQ(fixture.lua("return string.format('%.0f %.0f', boat.forward, boat.right)"), "1 1");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(function() boat.right = 2 end) return message:match('The \"forward\".*')"), "The \"forward\" and \"right\" inputs of a 3D boat go from -1 to 1.");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(world.addBoat, world, {body = hull}) return message:match('A 3D boat.*')"), "A 3D boat needs the options \"body\", the dynamic body of its hull, and \"water\", a force field of the kind \"buoyancy\" that it floats on.");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(world.addBoat, world, {body = hull, water = lake, sails = 2}) return message:match('Unknown.*')"), "Unknown option \"sails\".");
    EXPECT_EQ(fixture.lua("boat:destroy() local ok, message = pcall(function() return boat.forward end) return string.format('%s %s', tostring(boat.valid), message:match('The 3D boat.*'))"), "false The 3D boat was destroyed.");
}

// A plugin drives the car that the script made, and the script drives the car that the plugin made and handed over, whose object is the same each time and hands out its chassis. The car leaves with the owner of the plugin, whatever the script still holds.
TEST(PhysicsVehicle3DTest, SharesItsVehiclesWithPlugins) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        nodes = require('haylen.nodes')
        place = nodes.newWorld()
        world = physics3d.world(place)
        car = world:addWheeledVehicle({shape = physics3d.newBox({1.8, 0.6, 4}), position = {0, 1, 0}, wheels = {{position = {-0.9, -0.3, -1.4}}, {position = {0.9, -0.3, -1.4}}, {position = {-0.9, -0.3, 1.4}}, {position = {0.9, -0.3, 1.4}}}, differentials = {{leftWheel = 1, rightWheel = 2}}})
    )");
    // clang-format on

    const auto vehicles = fixture.engine().getClient<haylen::physics3d::Vehicles3DClient>();
    lua_State* state = fixture.lua();
    lua_getglobal(state, "car");
    const std::optional<HaylenInstance> given = RegisteredObjects::read(state, -1);
    lua_pop(state, 1);
    ASSERT_TRUE(given.has_value());
    const haylen::physics3d::Vehicles3DClient::VehicleOfWorld known = vehicles.fromInstance(*given);
    vehicles.setInput(known.world, known.vehicle, {.forward = 0.5F, .leftRatio = 1.0F, .rightRatio = 1.0F});
    EXPECT_EQ(fixture.lua("return car.forward"), "0.5");

    const auto lifetimes = fixture.engine().getClient<haylen::core::LifetimesClient>();
    const HaylenOwner owner = lifetimes.create({});
    const HaylenHandle chassis = fixture.engine().getClient<haylen::physics3d::Shapes3DClient>().create(owner, {.kind = haylen::physics3d::Backend3DClient::ShapeKind::Box, .density = 1000.0F, .size = {1.8F, 0.6F, 4.0F}});
    haylen::physics3d::Vehicles3DClient::WheeledOptions options = vehicles.getDefaultWheeledOptions();
    options.shape = chassis;
    options.position = {10.0F, 1.0F, 0.0F};
    std::array<HaylenPhysics3DWheeledVehicleMotion3DWheel, 2> wheels{options.wheels.front(), options.wheels.front()};
    wheels[0].position = {-0.9F, -0.3F, 0.0F};
    wheels[1].position = {0.9F, -0.3F, 0.0F};
    options.wheels = wheels;
    const HaylenHandle added = vehicles.addWheeled(known.world, owner, options);
    for (const char* name : {"first", "second"}) {
        RegisteredObjects::push(state, vehicles.getInstance(known.world, added));
        lua_setglobal(state, name);
    }

    EXPECT_EQ(fixture.lua("first.forward = 1 return string.format('%s %s %d %.0f', tostring(first == second), tostring(first == car), first.wheelCount, first.body.position.x)"), "true false 2 10");
    EXPECT_FLOAT_EQ(vehicles.getInput(known.world, added).forward, 1.0F);
    lifetimes.end(owner);
    EXPECT_EQ(fixture.lua("return string.format('%s %s %d', tostring(first.valid), tostring(car.valid), world.bodyCount)"), "false true 1");
}

// A vehicle and a character that outlive the end of their world turn invalid, and the collector frees them without reaching into the simulation that ended.
TEST(PhysicsVehicle3DTest, OutlivesTheEndOfItsWorld) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        nodes = require('haylen.nodes')
        place = nodes.newWorld()
        world = physics3d.world(place)
        car = world:addWheeledVehicle({shape = physics3d.newBox({1.8, 0.6, 4}), position = {0, 1, 0}, wheels = {{position = {-0.9, -0.3, -1.4}}, {position = {0.9, -0.3, -1.4}}, {position = {-0.9, -0.3, 1.4}}, {position = {0.9, -0.3, 1.4}}}, differentials = {{leftWheel = 1, rightWheel = 2}}})
        hero = world:addCharacter({shape = physics3d.newCapsule(1.8, 0.3), position = {10, 1, 0}})
        world:step(1 / 60)
        world:destroy()
    )");
    // clang-format on

    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_EQ(fixture.lua("return string.format('%s %s', tostring(car.valid), tostring(hero.valid))"), "false false");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(function() return car.rpm end) return message:match('The 3D physics.*')"), "The 3D physics world of the vehicle was destroyed.");
    EXPECT_EQ(fixture.lua("car:destroy() car = nil hero = nil collectgarbage() collectgarbage() return 'freed'"), "freed");
}

} // namespace haylen::lua::physics3d
