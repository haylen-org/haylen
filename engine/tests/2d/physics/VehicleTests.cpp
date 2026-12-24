#include <gtest/gtest.h>

#include <cmath>
#include <stdexcept>
#include <vector>

#include "2d/physics/box2d/Backend2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/2d/physics/TopDownVehicle2D.hpp"
#include "haylen/2d/physics/Vehicle2D.hpp"

namespace haylen::physics2d {

class Vehicle2DTest : public ::testing::Test {
  protected:
    void simulate(float seconds) {
        for (int step = 0; step < static_cast<int>(seconds * 60.0F); ++step) {
            world.step(1.0F / 60.0F);
        }
    }

    box2d::Backend2D backend;
    PhysicsWorld2D world{{}, backend};
};

TEST_F(Vehicle2DTest, DrivesOnItsMotorsAndBrakes) {
    static_cast<void>(world.addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(CollisionShape2D::Box{{20000.0F, 20.0F}}), .position = {0.0F, 200.0F}}));
    Vehicle2D car(world, {.position = {0.0F, 140.0F}, .drive = Vehicle2D::Drive::All});
    EXPECT_TRUE(car.isValid());
    simulate(1.0F);
    EXPECT_TRUE(car.isOnGround());
    const float start = car.getBody().getPosition().x;

    car.setForward(2.0F);
    EXPECT_FLOAT_EQ(car.getForward(), 1.0F);
    simulate(2.0F);
    EXPECT_GT(car.getBody().getPosition().x, start + 400.0F);
    EXPECT_GT(car.getSpeed(), 500.0F);
    // The wheels hang below the chassis on their springs.
    EXPECT_GT(car.getRearWheel().getPosition().y, car.getBody().getPosition().y);

    car.setForward(0.0F);
    car.setBrake(1.0F);
    simulate(1.5F);
    EXPECT_NEAR(car.getSpeed(), 0.0F, 5.0F);

    EXPECT_EQ(core::EnumNames<Vehicle2D::Drive>::fromName("front"), Vehicle2D::Drive::Front);
    EXPECT_EQ(core::EnumNames<Vehicle2D::Drive>::name(Vehicle2D::Drive::All), "all");
    car.destroy();
    EXPECT_FALSE(car.isValid());
    EXPECT_THROW(Vehicle2D(world, {.wheelRadius = 0.0F}), std::invalid_argument);
    EXPECT_THROW(Vehicle2D(world, {.suspensionTravel = -1.0F}), std::invalid_argument);
    EXPECT_THROW(Vehicle2D(world, {.acceleration = 0.0F}), std::invalid_argument);
    EXPECT_THROW(Vehicle2D(world, {.antiRoll = 2.0F}), std::invalid_argument);
    EXPECT_THROW(Vehicle2D(world, {.wheelFriction = -1.0F}), std::invalid_argument);
    EXPECT_EQ(world.getBodyCount(), 1U);
}

TEST_F(Vehicle2DTest, KeepsItsWheelsDownAndCoasts) {
    // Full throttle from rest and its release never stand the car on its wheels, and the released car rolls on.
    static_cast<void>(world.addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(CollisionShape2D::Box{{40000.0F, 20.0F}}), .position = {0.0F, 200.0F}}));
    Vehicle2D car(world, {.position = {0.0F, 140.0F}});
    simulate(0.5F);

    float steepest = 0.0F;
    car.setForward(1.0F);
    for (int step = 0; step < 180; ++step) {
        world.step(1.0F / 60.0F);
        steepest = std::max(steepest, std::abs(car.getBody().getRotation()));
    }

    const float cruising = car.getSpeed();
    car.setForward(0.0F);
    for (int step = 0; step < 120; ++step) {
        world.step(1.0F / 60.0F);
        steepest = std::max(steepest, std::abs(car.getBody().getRotation()));
    }

    EXPECT_LT(steepest, 0.35F);
    EXPECT_GT(car.getSpeed(), cruising * 0.5F);
    EXPECT_LT(car.getSpeed(), cruising);
}

TEST_F(Vehicle2DTest, StopsAtTheWallsOfAnOpenRoad) {
    // The walls at both ends of an open chain collide, so a car at full throttle stays on its road.
    const std::vector<math::Vec2> outline{{-400.0F, -300.0F}, {-400.0F, 200.0F}, {1600.0F, 200.0F}, {1600.0F, -300.0F}};
    static_cast<void>(world.addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(CollisionShape2D::Chain{.points = outline})}));
    Vehicle2D car(world, {.position = {0.0F, 140.0F}});
    car.setForward(1.0F);
    simulate(5.0F);
    EXPECT_LT(car.getBody().getPosition().x, 1600.0F);
    car.setForward(-1.0F);
    simulate(6.0F);
    EXPECT_GT(car.getBody().getPosition().x, -400.0F);
    EXPECT_LT(car.getBody().getPosition().y, 200.0F);
}

TEST_F(Vehicle2DTest, TurnsItsNoseInTheAir) {
    // Without ground under the wheels the throttle lifts the nose, which turns the chassis counter-clockwise on screen.
    PhysicsWorld2D space({.gravity = {}}, backend);
    Vehicle2D car(space, {.position = {0.0F, 0.0F}, .airControl = 6.0F});
    car.setForward(1.0F);

    for (int step = 0; step < 30; ++step) {
        space.step(1.0F / 60.0F);
    }

    EXPECT_FALSE(car.isOnGround());
    EXPECT_LT(car.getBody().getAngularVelocity(), -1.0F);
}

TEST_F(Vehicle2DTest, TopDownCarsSteerGripAndDrift) {
    PhysicsWorld2D flat({.gravity = {}}, backend);
    TopDownVehicle2D car(flat, {.position = {0.0F, 0.0F}});
    car.setForward(1.0F);

    for (int step = 0; step < 120; ++step) {
        flat.step(1.0F / 60.0F);
    }

    EXPECT_GT(car.getSpeed(), 600.0F);
    EXPECT_NEAR(car.getSlip(), 0.0F, 5.0F);

    // A gentle turn keeps the car on its tires, and the handbrake lets the rear slide out.
    car.setRight(0.3F);

    for (int step = 0; step < 30; ++step) {
        flat.step(1.0F / 60.0F);
    }

    EXPECT_GT(car.getBody().getRotation(), 0.1F);
    EXPECT_GT(car.getSteeringAngle(), 0.0F);
    car.setRight(1.0F);
    car.setHandBrake(true);
    bool drifted = false;
    for (int step = 0; step < 60; ++step) {
        flat.step(1.0F / 60.0F);
        drifted = drifted || car.isDrifting();
    }

    EXPECT_TRUE(drifted);

    car.setForward(0.0F);
    car.setHandBrake(false);
    car.setRight(0.0F);
    car.setBrake(1.0F);

    for (int step = 0; step < 120; ++step) {
        flat.step(1.0F / 60.0F);
    }

    EXPECT_NEAR(car.getBody().getLinearVelocity().getLength(), 0.0F, 5.0F);
    EXPECT_THROW(TopDownVehicle2D(flat, {.grip = 0.0F}), std::invalid_argument);
    EXPECT_THROW(TopDownVehicle2D(flat, {.frontAxle = -40.0F}), std::invalid_argument);
}

// A game keeps many parked cars, and sets the controls of every car in every frame.
TEST_F(Vehicle2DTest, RestsWhileItIsParked) {
    static_cast<void>(world.addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(CollisionShape2D::Box{{20000.0F, 20.0F}}), .position = {0.0F, 200.0F}}));
    Vehicle2D car(world, {.position = {0.0F, 140.0F}});
    int awake = 0;
    for (int step = 0; step < 600; ++step) {
        car.setForward(0.0F);
        car.setBrake(0.0F);
        world.step(1.0F / 60.0F);
        awake += step >= 480 && car.getBody().isAwake() ? 1 : 0;
    }

    EXPECT_EQ(awake, 0);
    const float parked = car.getBody().getPosition().x;
    car.setForward(1.0F);
    simulate(1.0F);
    EXPECT_GT(car.getBody().getPosition().x, parked + 100.0F);
}

// The front tires of a parked car seen from above still turn while it sleeps, and a car that its throttle holds against its brake starts once the brake lets go.
TEST_F(Vehicle2DTest, RestsATopDownCarOnlyWithoutAThrottle) {
    PhysicsWorld2D flat({.gravity = {}}, backend);
    TopDownVehicle2D car(flat, {});
    // clang-format off
    const auto simulateFlat = [&flat](int steps) {
        for (int step = 0; step < steps; ++step) {
            flat.step(1.0F / 60.0F);
        }
    };
    // clang-format on

    simulateFlat(60);
    EXPECT_FALSE(car.getBody().isAwake());
    car.setRight(1.0F);
    simulateFlat(60);
    EXPECT_FALSE(car.getBody().isAwake());
    EXPECT_NEAR(car.getSteeringAngle(), car.getOptions().maxSteerAngle, 1e-3F);

    car.setRight(0.0F);
    simulateFlat(60);
    car.setBrake(1.0F);
    car.setForward(1.0F);
    simulateFlat(120);
    car.setBrake(0.0F);
    simulateFlat(60);
    EXPECT_GT(car.getSpeed(), 100.0F);
}

} // namespace haylen::physics2d
