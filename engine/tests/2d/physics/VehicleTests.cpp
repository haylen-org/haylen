#include <gtest/gtest.h>

#include <cmath>
#include <stdexcept>
#include <vector>

#include "2d/physics/box2d/Backend2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/TopDownVehicle2D.hpp"
#include "haylen/2d/physics/Vehicle2D.hpp"
#include "haylen/2d/physics/World2D.hpp"

namespace haylen::physics2d {

class VehicleTest : public ::testing::Test {
  protected:
    void simulate(float seconds) {
        for (int step = 0; step < static_cast<int>(seconds * 60.0F); ++step) {
            world.step(1.0F / 60.0F);
        }
    }

    box2d::Backend2D backend;
    World2D world{{}, backend};
};

TEST_F(VehicleTest, DrivesOnItsMotorsAndBrakes) {
    (void)world.addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(CollisionShape2D::Box{{20000.0F, 20.0F}}), .position = {0.0F, 200.0F}});
    Vehicle2D car(world, {.position = {0.0F, 140.0F}, .drive = Vehicle2D::Drive::All});
    EXPECT_TRUE(car.isValid());
    simulate(1.0F);
    EXPECT_TRUE(car.isGrounded());
    const float start = car.getChassis().getPosition().x;

    car.setThrottle(2.0F);
    EXPECT_FLOAT_EQ(car.getThrottle(), 1.0F);
    simulate(2.0F);
    EXPECT_GT(car.getChassis().getPosition().x, start + 400.0F);
    EXPECT_GT(car.getSpeed(), 500.0F);
    // The wheels hang below the chassis on their springs.
    EXPECT_GT(car.getRearWheel().getPosition().y, car.getChassis().getPosition().y);

    car.setThrottle(0.0F);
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

TEST_F(VehicleTest, KeepsItsWheelsDownAndCoasts) {
    // Full throttle from rest and its release never stand the car on its wheels, and the released car rolls on.
    (void)world.addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(CollisionShape2D::Box{{40000.0F, 20.0F}}), .position = {0.0F, 200.0F}});
    Vehicle2D car(world, {.position = {0.0F, 140.0F}});
    simulate(0.5F);

    float steepest = 0.0F;
    car.setThrottle(1.0F);
    for (int step = 0; step < 180; ++step) {
        world.step(1.0F / 60.0F);
        steepest = std::max(steepest, std::abs(car.getChassis().getRotation()));
    }

    const float cruising = car.getSpeed();
    car.setThrottle(0.0F);
    for (int step = 0; step < 120; ++step) {
        world.step(1.0F / 60.0F);
        steepest = std::max(steepest, std::abs(car.getChassis().getRotation()));
    }

    EXPECT_LT(steepest, 0.35F);
    EXPECT_GT(car.getSpeed(), cruising * 0.5F);
    EXPECT_LT(car.getSpeed(), cruising);
}

TEST_F(VehicleTest, StopsAtTheWallsOfAnOpenRoad) {
    // The walls at both ends of an open chain collide, so a car at full throttle stays on its road.
    const std::vector<math::Vec2> outline{{-400.0F, -300.0F}, {-400.0F, 200.0F}, {1600.0F, 200.0F}, {1600.0F, -300.0F}};
    (void)world.addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(CollisionShape2D::Chain{.points = outline})});
    Vehicle2D car(world, {.position = {0.0F, 140.0F}});
    car.setThrottle(1.0F);
    simulate(5.0F);
    EXPECT_LT(car.getChassis().getPosition().x, 1600.0F);
    car.setThrottle(-1.0F);
    simulate(6.0F);
    EXPECT_GT(car.getChassis().getPosition().x, -400.0F);
    EXPECT_LT(car.getChassis().getPosition().y, 200.0F);
}

TEST_F(VehicleTest, TurnsItsNoseInTheAir) {
    // Without ground under the wheels the throttle lifts the nose, which turns the chassis counter-clockwise on screen.
    World2D space({.gravity = {}}, backend);
    Vehicle2D car(space, {.position = {0.0F, 0.0F}, .airControl = 6.0F});
    car.setThrottle(1.0F);

    for (int step = 0; step < 30; ++step) {
        space.step(1.0F / 60.0F);
    }

    EXPECT_FALSE(car.isGrounded());
    EXPECT_LT(car.getChassis().getAngularVelocity(), -1.0F);
}

TEST_F(VehicleTest, TopDownCarsSteerGripAndDrift) {
    World2D flat({.gravity = {}}, backend);
    TopDownVehicle2D car(flat, {.position = {0.0F, 0.0F}});
    car.setThrottle(1.0F);

    for (int step = 0; step < 120; ++step) {
        flat.step(1.0F / 60.0F);
    }

    EXPECT_GT(car.getSpeed(), 600.0F);
    EXPECT_NEAR(car.getSlip(), 0.0F, 5.0F);

    // A gentle turn keeps the car on its tires, and the handbrake lets the rear slide out.
    car.setSteering(0.3F);

    for (int step = 0; step < 30; ++step) {
        flat.step(1.0F / 60.0F);
    }

    EXPECT_GT(car.getBody().getRotation(), 0.1F);
    EXPECT_GT(car.getSteeringAngle(), 0.0F);
    car.setSteering(1.0F);
    car.setHandbrake(true);
    bool drifted = false;
    for (int step = 0; step < 60; ++step) {
        flat.step(1.0F / 60.0F);
        drifted = drifted || car.isDrifting();
    }

    EXPECT_TRUE(drifted);

    car.setThrottle(0.0F);
    car.setHandbrake(false);
    car.setSteering(0.0F);
    car.setBrake(1.0F);

    for (int step = 0; step < 120; ++step) {
        flat.step(1.0F / 60.0F);
    }

    EXPECT_NEAR(car.getBody().getLinearVelocity().getLength(), 0.0F, 5.0F);
    EXPECT_THROW(TopDownVehicle2D(flat, {.grip = 0.0F}), std::invalid_argument);
    EXPECT_THROW(TopDownVehicle2D(flat, {.frontAxle = -40.0F}), std::invalid_argument);
}

} // namespace haylen::physics2d
