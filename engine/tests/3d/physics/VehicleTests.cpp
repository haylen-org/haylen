#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>

#include "3d/physics/jolt/Backend.hpp"
#include "haylen/3d/physics/WheeledVehicle3D.hpp"
#include "haylen/3d/physics/World.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::physics3d {

class PhysicsVehicle3DTest : public ::testing::Test {
  protected:
    static constexpr float kStep = 1.0F / 60.0F;

    [[nodiscard]] std::shared_ptr<const CollisionShape3D> make(CollisionShape3D::Geometry geometry) const {
        return backend.createShape({.geometry = std::move(geometry)});
    }

    // A floor whose top lies at zero, a kilometer wide.
    Body addFloor(World& world) const {
        return world.addBody({.type = Body::Type::Static, .shape = make(CollisionShape3D::Box{.size = {1000.0F, 1.0F, 1000.0F}}), .position = {0.0F, -0.5F, 0.0F}, .friction = 1.0F});
    }

    // A car of four wheels that faces negative z, drives its front wheels, steers them, holds its rear wheels with the hand brake and keeps from rolling with two anti-roll bars.
    [[nodiscard]] WheeledVehicle3D::Options car() const {
        WheeledVehicle3D::Options options{.shape = make(CollisionShape3D::Box{.size = {1.8F, 0.6F, 4.0F}}), .position = {0.0F, 1.0F, 0.0F}, .centerOfMass = math::Vec3{0.0F, -0.3F, 0.0F}};
        for (const math::Vec3 position : {math::Vec3{-0.9F, -0.3F, -1.4F}, math::Vec3{0.9F, -0.3F, -1.4F}, math::Vec3{-0.9F, -0.3F, 1.4F}, math::Vec3{0.9F, -0.3F, 1.4F}}) {
            const bool front = position.z < 0.0F;
            options.wheels.push_back({.position = position, .maxSteerAngle = front ? 0.5F : 0.0F, .maxHandBrakeTorque = front ? 0.0F : 4000.0F});
        }

        options.differentials.push_back({.leftWheel = 0, .rightWheel = 1});
        options.antiRollBars = {{.leftWheel = 0, .rightWheel = 1}, {.leftWheel = 2, .rightWheel = 3}};
        return options;
    }

    // A motorcycle of two wheels, the front one first, that faces negative z and drives its rear wheel.
    [[nodiscard]] WheeledVehicle3D::Options motorcycle() const {
        WheeledVehicle3D::Options options{.shape = make(CollisionShape3D::Box{.size = {0.4F, 0.6F, 1.6F}}), .position = {0.0F, 1.0F, 0.0F}, .mass = 240.0F, .centerOfMass = math::Vec3{0.0F, -0.3F, 0.0F}};
        options.wheels = {{.position = {0.0F, -0.3F, -0.75F}, .maxSteerAngle = 0.5F}, {.position = {0.0F, -0.3F, 0.75F}, .maxSteerAngle = 0.0F}};
        options.engine.maxTorque = 150.0F;
        options.differentials.push_back({.leftWheel = std::nullopt, .rightWheel = 1});
        options.lean = WheeledVehicle3D::Lean{};
        return options;
    }

    static void drive(World& world, WheeledVehicle3D& vehicle, WheeledVehicle3D::Input input, int steps) {
        vehicle.setInput(input);
        for (int step = 0; step < steps; ++step) {
            world.step(kStep);
        }
    }

    [[nodiscard]] static float uprightness(const WheeledVehicle3D& vehicle) {
        return vehicle.getBody().getRotation().rotate({0.0F, 1.0F, 0.0F}).y;
    }

    // Returns the message of the exception of the type that the call throws, or an empty text when it throws none.
    template <typename Error, typename Call> static std::string refusal(Call call) {
        try {
            call();
        } catch (const Error& error) {
            return error.what();
        }

        return {};
    }

    jolt::Backend backend;
};

TEST_F(PhysicsVehicle3DTest, AcceleratesStraightAlongItsForwardDirectionAndShiftsUp) {
    World world({}, backend);
    const Body floor = addFloor(world);
    WheeledVehicle3D vehicle(world, car());
    drive(world, vehicle, {}, 60);
    ASSERT_TRUE(vehicle.getWheel(0).contact);
    ASSERT_TRUE(vehicle.getWheel(0).ground);
    EXPECT_EQ(*vehicle.getWheel(0).ground, floor);

    drive(world, vehicle, {.forward = 1.0F}, 420);
    const math::Vec3 velocity = vehicle.getBody().getLinearVelocity();
    EXPECT_GT(-velocity.z, 14.0F);
    EXPECT_LT(std::abs(vehicle.getBody().getPosition().x), 0.5F);
    EXPECT_GE(vehicle.getGear(), 2);
    EXPECT_GT(vehicle.getEngineRPM(), 1000.0F);
    EXPECT_GT(uprightness(vehicle), 0.98F);
}

TEST_F(PhysicsVehicle3DTest, BrakesToAStopWithoutTurningOrTipping) {
    World world({}, backend);
    addFloor(world);
    WheeledVehicle3D vehicle(world, car());
    drive(world, vehicle, {}, 60);
    drive(world, vehicle, {.forward = 1.0F}, 180);
    const float moving = vehicle.getBody().getLinearVelocity().getLength();
    ASSERT_GT(moving, 8.0F);

    drive(world, vehicle, {.brake = 1.0F}, 240);
    EXPECT_LT(vehicle.getBody().getLinearVelocity().getLength(), 0.1F);
    EXPECT_LT(std::abs(vehicle.getBody().getPosition().x), 0.5F);
    EXPECT_GT(uprightness(vehicle), 0.98F);
}

// Steering right at a moderate speed turns the car clockwise as seen from above, while its anti-roll bars keep it upright.
TEST_F(PhysicsVehicle3DTest, CornersStablyWhereItSteers) {
    World world({}, backend);
    addFloor(world);
    WheeledVehicle3D vehicle(world, car());
    drive(world, vehicle, {}, 60);
    drive(world, vehicle, {.forward = 0.5F}, 120);
    float lowest = 1.0F;
    float turned = 0.0F;
    vehicle.setInput({.forward = 0.5F, .right = 1.0F});
    for (int step = 0; step < 240; ++step) {
        world.step(kStep);
        lowest = std::min(lowest, uprightness(vehicle));
        turned += vehicle.getBody().getAngularVelocity().y * kStep;
    }

    EXPECT_GT(lowest, 0.9F);
    EXPECT_LT(turned, -1.0F);
}

TEST_F(PhysicsVehicle3DTest, RidesAMotorcycleUprightAndLeansIntoItsTurns) {
    World world({}, backend);
    addFloor(world);
    WheeledVehicle3D bike(world, motorcycle());
    drive(world, bike, {}, 60);
    drive(world, bike, {.forward = 0.6F}, 180);
    EXPECT_GT(uprightness(bike), 0.98F);
    EXPECT_GT(-bike.getBody().getLinearVelocity().z, 4.0F);

    drive(world, bike, {.forward = 0.6F, .right = 0.5F}, 60);
    const math::Vec3 side = bike.getBody().getRotation().rotate({1.0F, 0.0F, 0.0F});
    EXPECT_LT(side.y, -0.05F);
    EXPECT_GT(uprightness(bike), 0.7F);
}

TEST_F(PhysicsVehicle3DTest, RefusesOptionsWithSentencesThatNameThemAndOwnsItsChassis) {
    World world({}, backend);
    WheeledVehicle3D::Options bare = car();
    bare.wheels.clear();
    EXPECT_EQ(refusal<std::invalid_argument>([&] { static_cast<void>(WheeledVehicle3D(world, bare)); }), "A 3D vehicle needs at least one wheel.");
    WheeledVehicle3D::Options stray = car();
    stray.differentials.push_back({.leftWheel = 4, .rightWheel = 5});
    EXPECT_EQ(refusal<std::invalid_argument>([&] { static_cast<void>(WheeledVehicle3D(world, stray)); }), "The differentials and anti-roll bars of a 3D vehicle name two different wheels, or a differential one wheel, by their places in the list of wheels.");
    WheeledVehicle3D::Options quad = car();
    quad.lean = WheeledVehicle3D::Lean{};
    EXPECT_EQ(refusal<std::invalid_argument>([&] { static_cast<void>(WheeledVehicle3D(world, quad)); }), "A 3D motorcycle needs two wheels, the front wheel first.");

    auto vehicle = std::make_unique<WheeledVehicle3D>(world, car());
    EXPECT_EQ(refusal<std::invalid_argument>([&] { vehicle->setInput({.forward = 2.0F}); }), "The \"forward\" and \"right\" inputs of a 3D vehicle go from -1 to 1, and its \"brake\" and \"handBrake\" from 0 to 1.");
    EXPECT_EQ(refusal<std::invalid_argument>([&] { vehicle->setGear(9); }), "The gearbox of the 3D vehicle has no such gear.");
    Body chassis = vehicle->getBody();
    EXPECT_EQ(refusal<std::logic_error>([&] { chassis.destroy(); }), "The body of a 3D vehicle belongs to the vehicle. Change it through the vehicle.");
    EXPECT_EQ(world.getStats().bodies, 1);
    vehicle.reset();
    EXPECT_FALSE(chassis.isValid());
    EXPECT_EQ(world.getStats().bodies, 0);
}

} // namespace haylen::physics3d
