#include <gtest/gtest.h>

#include <cmath>
#include <memory>
#include <stdexcept>
#include <string>

#include "3d/physics/jolt/Backend3D.hpp"
#include "haylen/3d/physics/Boat3D.hpp"
#include "haylen/3d/physics/ForceField3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"

namespace haylen::physics3d {

class PhysicsBoat3DTest : public ::testing::Test {
  protected:
    static constexpr float kStep = 1.0F / 60.0F;

    // A hull of 2 by 1 by 5 meters of wood light enough to float with a third of it under the surface, which faces negative z.
    Body3D addHull(PhysicsWorld3D& world) const {
        const std::shared_ptr<const CollisionShape3D> hull = backend->createShape({.geometry = CollisionShape3D::Box{.size = {2.0F, 1.0F, 5.0F}}, .density = 300.0F});
        return world.addBody({.shape = hull, .position = {0.0F, 0.5F, 0.0F}});
    }

    // Water 10 meters deep whose surface lies at zero.
    static ForceField3D::Options water() {
        return {.kind = ForceField3D::Kind::Buoyancy, .position = {0.0F, -5.0F, 0.0F}, .size = {400.0F, 10.0F, 400.0F}, .linearDrag = 0.5F, .angularDrag = 0.05F};
    }

    // A boat whose propeller sits under the stern.
    static Boat3D::Options boatOptions(const Body3D& hull) {
        return {.body = hull, .thrustPoint = {0.0F, -0.4F, 2.4F}, .maxThrust = 12000.0F};
    }

    static void run(PhysicsWorld3D& world, int steps) {
        for (int step = 0; step < steps; ++step) {
            world.step(kStep);
        }
    }

    [[nodiscard]] static float uprightness(const Body3D& hull) {
        return hull.getRotation().rotate({0.0F, 1.0F, 0.0F}).y;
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

    std::shared_ptr<jolt::Backend3D> backend = std::make_shared<jolt::Backend3D>();
};

// The boat without input acts on nothing, so the hull settles level in still water and sleeps on.
TEST_F(PhysicsBoat3DTest, FloatsLevelAtRestAndSleepsInStillWater) {
    PhysicsWorld3D world({}, backend);
    const Body3D hull = addHull(world);
    ForceField3D lake(world, water());
    Boat3D boat(world, lake, boatOptions(hull));

    run(world, 900);
    EXPECT_TRUE(boat.isInWater());
    EXPECT_GT(uprightness(hull), 0.999F);
    EXPECT_NEAR(hull.getPosition().y, 0.2F, 0.1F);
    ASSERT_FALSE(hull.isAwake());

    run(world, 120);
    EXPECT_FALSE(hull.isAwake());
    EXPECT_TRUE(boat.isInWater());
}

// The propeller pushes the hull straight ahead, and the rudder turns it clockwise as seen from above when it steers right.
TEST_F(PhysicsBoat3DTest, GoesWhereItPointsAndTurnsWhereItSteers) {
    PhysicsWorld3D world({}, backend);
    const Body3D hull = addHull(world);
    ForceField3D lake(world, water());
    Boat3D boat(world, lake, boatOptions(hull));
    run(world, 120);

    boat.setInput({.forward = 1.0F});
    run(world, 300);
    const math::Vec3 velocity = hull.getLinearVelocity();
    EXPECT_GT(-velocity.z, 2.0F);
    EXPECT_LT(std::abs(velocity.x), 0.1F);
    EXPECT_LT(std::abs(hull.getPosition().x), 0.5F);

    float turned = 0.0F;
    boat.setInput({.forward = 1.0F, .right = 1.0F});
    for (int step = 0; step < 180; ++step) {
        world.step(kStep);
        turned += hull.getAngularVelocity().y * kStep;
    }

    EXPECT_LT(turned, -0.5F);
    EXPECT_GT(uprightness(hull), 0.95F);
}

// A hull moving as fast across as along loses its speed across at the rate of 2 a second and along at 0.1, while the drags of the water and of the body take the same share of both, so after a second the speed across is e^-1.9 of the speed along.
TEST_F(PhysicsBoat3DTest, HoldsItsHullAcrossMoreThanAlongIt) {
    PhysicsWorld3D world({}, backend);
    Body3D hull = addHull(world);
    ForceField3D lake(world, water());
    Boat3D boat(world, lake, boatOptions(hull));
    run(world, 120);

    hull.setLinearVelocity({2.0F, 0.0F, -2.0F});
    run(world, 60);
    const math::Vec3 velocity = hull.getLinearVelocity();
    EXPECT_NEAR(velocity.x / -velocity.z, std::exp(-1.9F), 0.01F);
}

// The drags of the hull hold it to the water that moves under it, so a boat without thrust drifts with the current of the flow map.
TEST_F(PhysicsBoat3DTest, DriftsWithTheCurrentOfTheFlowMap) {
    PhysicsWorld3D world({}, backend);
    const Body3D hull = addHull(world);
    ForceField3D::Options options = water();
    options.flowMap = {{2.0F, 0.0F}};
    options.flowMapColumns = 1;
    ForceField3D river(world, options);
    Boat3D boat(world, river, boatOptions(hull));
    run(world, 600);
    EXPECT_GT(hull.getLinearVelocity().x, 1.8F);
}

TEST_F(PhysicsBoat3DTest, SlowsDownWhenTheThrustStops) {
    PhysicsWorld3D world({}, backend);
    const Body3D hull = addHull(world);
    ForceField3D lake(world, water());
    Boat3D boat(world, lake, boatOptions(hull));
    run(world, 120);
    boat.setInput({.forward = 1.0F});
    run(world, 300);
    const float cruising = hull.getLinearVelocity().getLength();
    ASSERT_GT(cruising, 2.0F);

    boat.setInput({});
    run(world, 300);
    EXPECT_LT(hull.getLinearVelocity().getLength(), cruising * 0.25F);
}

// A propeller out of the water pushes nothing.
TEST_F(PhysicsBoat3DTest, PushesOnlyWhileItsPropellerIsUnderTheSurface) {
    PhysicsWorld3D world({.gravity = {}}, backend);
    const Body3D hull = addHull(world);
    ForceField3D lake(world, water());
    Boat3D::Options options = boatOptions(hull);
    options.thrustPoint = {0.0F, 2.0F, 2.4F};
    Boat3D boat(world, lake, options);
    boat.setInput({.forward = 1.0F});

    run(world, 60);
    EXPECT_LT(hull.getLinearVelocity().getLength(), 0.01F);
}

TEST_F(PhysicsBoat3DTest, RefusesOptionsWithSentencesThatNameThem) {
    PhysicsWorld3D world({}, backend);
    const Body3D hull = addHull(world);
    ForceField3D lake(world, water());
    ForceField3D wind(world, {.kind = ForceField3D::Kind::Wind, .radius = 10.0F});
    const Body3D pier = world.addBody({.type = Body3D::Type::Static, .shape = backend->createShape({.geometry = CollisionShape3D::Box{.size = {1.0F, 1.0F, 1.0F}}}), .position = {10.0F, 0.0F, 0.0F}});

    EXPECT_EQ(refusal<std::invalid_argument>([&] { static_cast<void>(Boat3D(world, lake, boatOptions(pier))); }), "A 3D boat needs the option \"body\", a live dynamic body of its world.");
    EXPECT_EQ(refusal<std::invalid_argument>([&] { static_cast<void>(Boat3D(world, wind, boatOptions(hull))); }), "A 3D boat floats on water, a force field of the kind \"buoyancy\" of its world.");
    Boat3D::Options skewed = boatOptions(hull);
    skewed.up = {0.0F, 0.0F, -1.0F};
    EXPECT_EQ(refusal<std::invalid_argument>([&] { static_cast<void>(Boat3D(world, lake, skewed)); }), "The \"forward\" and \"up\" directions of a 3D boat must be vectors of length one at a right angle.");
    Boat3D::Options backward = boatOptions(hull);
    backward.sideDrag = -1.0F;
    EXPECT_EQ(refusal<std::invalid_argument>([&] { static_cast<void>(Boat3D(world, lake, backward)); }), "A 3D boat needs a finite \"thrustPoint\" and a \"maxThrust\", a \"maxRudderAngle\" and drags of zero or more.");

    Boat3D boat(world, lake, boatOptions(hull));
    EXPECT_EQ(refusal<std::invalid_argument>([&] { boat.setInput({.right = 2.0F}); }), "The \"forward\" and \"right\" inputs of a 3D boat go from -1 to 1.");
    boat.remove();
    EXPECT_FALSE(boat.isValid());
    EXPECT_EQ(refusal<std::logic_error>([&] { static_cast<void>(boat.getInput()); }), "The 3D boat was removed.");
}

} // namespace haylen::physics3d
