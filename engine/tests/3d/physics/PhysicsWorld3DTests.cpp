#include <gtest/gtest.h>

#include <cmath>
#include <limits>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>

#include "3d/physics/jolt/Backend3D.hpp"
#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/3d/physics/ForceField3D.hpp"
#include "haylen/3d/physics/Joint3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/physics/Raycast3D.hpp"
#include "haylen/3d/physics/WorldSettings3D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::physics3d {

class PhysicsWorld3DTest : public ::testing::Test {
  protected:
    static constexpr float kStep = 1.0F / 60.0F;

    // Floats hold about four decimals a kilometer from the origin.
    static constexpr float kTolerance = 1.0e-3F;

    // Returns the message of the `std::invalid_argument` that the call throws, or an empty text when it throws none.
    template <typename Call> static std::string refusal(Call call) {
        try {
            call();
        } catch (const std::invalid_argument& error) {
            return error.what();
        }

        return {};
    }

    static void expectNear(math::Vec3 actual, math::Vec3 expected) {
        EXPECT_NEAR(actual.x, expected.x, kTolerance);
        EXPECT_NEAR(actual.y, expected.y, kTolerance);
        EXPECT_NEAR(actual.z, expected.z, kTolerance);
    }

    jolt::Backend3D backend;
};

TEST_F(PhysicsWorld3DTest, PullsDownWithStandardGravityInMeters) {
    const PhysicsWorld3D world({}, backend);
    EXPECT_EQ(world.getGravity().x, 0.0F);
    EXPECT_EQ(world.getGravity().y, -math::Math::kStandardGravity);
    EXPECT_EQ(world.getGravity().z, 0.0F);
    EXPECT_EQ(world.getBackendName(), "jolt");
}

TEST_F(PhysicsWorld3DTest, RefusesSettingsOutsideTheirRange) {
    EXPECT_EQ(refusal([this] { PhysicsWorld3D(WorldSettings3D{.velocitySteps = 1}, backend); }), "The value of \"velocitySteps\" must be from 2 to 64.");
    EXPECT_EQ(refusal([this] { PhysicsWorld3D(WorldSettings3D{.maxBodies = 0}, backend); }), "The value of \"maxBodies\" must be from 1 to 8388607.");
    EXPECT_EQ(refusal([this] { PhysicsWorld3D(WorldSettings3D{.gravity = {0.0F, std::numeric_limits<float>::infinity(), 0.0F}}, backend); }), "The value of \"gravity\" must be a vector of three finite numbers.");
    EXPECT_EQ(refusal([this] { PhysicsWorld3D(WorldSettings3D{.threads = 2}, backend); }), "A 3D physics world that steps on more than one thread needs the job system of the engine.");
}

TEST_F(PhysicsWorld3DTest, ChangesItsSettingsAndKeepsThemWhenAValueIsRefused) {
    PhysicsWorld3D world({}, backend);
    world.setGravity({0.0F, -1.62F, 0.0F});
    world.setVelocitySteps(12);
    world.setSleepEnabled(false);
    EXPECT_EQ(world.getGravity().y, -1.62F);
    EXPECT_EQ(world.getVelocitySteps(), 12);
    EXPECT_FALSE(world.isSleepEnabled());

    EXPECT_EQ(refusal([&world] { world.setPositionSteps(65); }), "The value of \"positionSteps\" must be from 0 to 64.");
    EXPECT_EQ(world.getPositionSteps(), 2);
}

TEST_F(PhysicsWorld3DTest, StepsByATimeOfZeroSecondsOrMore) {
    PhysicsWorld3D world({}, backend);
    world.step(1.0F / 60.0F);
    world.step(0.0F);
    EXPECT_EQ(world.getLastStep(), 0.0F);
    EXPECT_EQ(world.getStats().bodies, 0);
    EXPECT_EQ(refusal([&world] { world.step(-1.0F); }), "A step of a 3D physics world takes a time of zero seconds or more.");
    EXPECT_EQ(refusal([&world] { world.step(std::nanf("")); }), "A step of a 3D physics world takes a time of zero seconds or more.");
}

TEST_F(PhysicsWorld3DTest, EndsEveryLaterCallOnceDestroyed) {
    PhysicsWorld3D world({}, backend);
    world.destroy();
    world.destroy();
    EXPECT_TRUE(world.isDestroyed());
    EXPECT_THROW(world.step(1.0F / 60.0F), std::logic_error);
    EXPECT_THROW(world.setGravity({}), std::logic_error);
    EXPECT_THROW(static_cast<void>(world.getStats()), std::logic_error);
    EXPECT_THROW(static_cast<void>(world.computeStateHash()), std::logic_error);
}

TEST_F(PhysicsWorld3DTest, HashesTheSameStateOfTwoWorldsThatStepAlike) {
    PhysicsWorld3D first({}, backend);
    PhysicsWorld3D second({}, backend);
    for (int step = 0; step < 10; ++step) {
        first.step(1.0F / 60.0F);
        second.step(1.0F / 60.0F);
    }

    EXPECT_EQ(first.computeStateHash(), second.computeStateHash());
}

TEST_F(PhysicsWorld3DTest, MovesItsOriginWithItsBodiesJointsPulleysAndHelpers) {
    PhysicsWorld3D world({.interpolate = true}, backend);
    const std::shared_ptr<const CollisionShape3D> ball = backend.createShape({.geometry = CollisionShape3D::Sphere{}});
    Body3D falling = world.addBody({.shape = ball, .position = {1000.0F, 10.0F, 500.0F}, .linearVelocity = {2.0F, 0.0F, 0.0F}, .linearDamping = 0.0F});
    const Body3D hanging = world.addBody({.shape = ball, .position = {1000.0F, 3.0F, 500.0F}});
    world.addJoint(Joint3D::Type::Point, hanging, std::nullopt, {.point = {1000.0F, 4.0F, 500.0F}});
    const Body3D left = world.addBody({.shape = ball, .position = {998.0F, 3.0F, 510.0F}});
    const Body3D right = world.addBody({.shape = ball, .position = {1002.0F, 3.0F, 510.0F}});
    world.addJoint(Joint3D::Type::Pulley, left, right, {.point = {998.0F, 3.0F, 510.0F}, .secondPoint = math::Vec3{1002.0F, 3.0F, 510.0F}, .fixedPoint = {998.0F, 6.0F, 510.0F}, .secondFixedPoint = {1002.0F, 6.0F, 510.0F}});
    ForceField3D field(world, {.position = {1000.0F, 0.0F, 520.0F}, .radius = 2.0F});
    Raycast3D ray(world, {.origin = {1000.0F, 20.0F, 500.0F}, .length = 30.0F});
    world.step(kStep);

    const math::Vec3 offset{1000.0F, 5.0F, 500.0F};
    const math::Vec3 position = falling.getPosition();
    const math::Vec3 velocity = falling.getLinearVelocity();
    ASSERT_TRUE(ray.getHit().has_value());
    const math::Vec3 hitPoint = ray.getHit()->hit.point;
    world.shiftOrigin(offset);

    expectNear(falling.getPosition(), position - offset);
    expectNear(falling.getLinearVelocity(), velocity);
    expectNear(world.getInterpolatedTransform(falling, 0.0F).position, position - offset);
    expectNear(field.getOptions().position, {0.0F, -5.0F, 20.0F});
    expectNear(ray.getRay().origin, {0.0F, 15.0F, 0.0F});
    expectNear(ray.getHit()->hit.point, hitPoint - offset);

    for (int step = 0; step < 60; ++step) {
        world.step(kStep);
    }

    EXPECT_NEAR(math::Vec3::distance(hanging.getPosition(), {0.0F, -1.0F, 0.0F}), 1.0F, 0.05F);
    EXPECT_NEAR(math::Vec3::distance(left.getPosition(), {-2.0F, -2.0F, 10.0F}), 0.0F, 0.05F);
    EXPECT_NEAR(math::Vec3::distance(right.getPosition(), {2.0F, -2.0F, 10.0F}), 0.0F, 0.05F);
    EXPECT_EQ(refusal([&world] { world.shiftOrigin({std::nanf(""), 0.0F, 0.0F}); }), "The offset of the origin of a 3D physics world must be a vector of three finite numbers.");
}

TEST_F(PhysicsWorld3DTest, ReadsThePhysics3DSectionOfHaylenJson) {
    WorldSettings3D settings;
    settings.readSection(core::Json::parse(R"({"gravity": [0, -1.62, 0], "velocitySteps": 8, "sleepEnabled": false, "maxBodies": 2048})"));
    EXPECT_EQ(settings.gravity.y, -1.62F);
    EXPECT_EQ(settings.velocitySteps, 8);
    EXPECT_FALSE(settings.sleepEnabled);
    EXPECT_EQ(settings.maxBodies, 2048);
}

TEST_F(PhysicsWorld3DTest, NamesTheKeyOfHaylenJsonThatItRefuses) {
    WorldSettings3D settings;
    EXPECT_EQ(refusal([&settings] { settings.readSection(core::Json::parse(R"({"velocity": 8})")); }), "Unknown key \"velocity\" in the \"physics3d\" section of \"haylen.json\".");
    EXPECT_EQ(refusal([&settings] { settings.readSection(core::Json::parse(R"({"velocitySteps": 8.5})")); }), "The value of \"physics3d.velocitySteps\" in \"haylen.json\" has the wrong type.");
    EXPECT_EQ(refusal([&settings] { settings.readSection(core::Json::parse(R"({"sleepEnabled": 1})")); }), "The value of \"physics3d.sleepEnabled\" in \"haylen.json\" has the wrong type.");
    EXPECT_EQ(refusal([&settings] { settings.readSection(core::Json::parse(R"({"gravity": [0, -9.8]})")); }), "The value of \"physics3d.gravity\" in \"haylen.json\" must be a list of three numbers, such as [0, -1.62, 0].");
    EXPECT_EQ(refusal([&settings] { settings.readSection(core::Json::parse(R"({"threads": 0})")); }), "The value of \"physics3d.threads\" in \"haylen.json\" must be from 1 to 64.");
    EXPECT_EQ(refusal([&settings] { settings.readSection(core::Json::parse("[]")); }), "The \"physics3d\" section of \"haylen.json\" must be an object of settings, such as {\"velocitySteps\": 10}.");
}

} // namespace haylen::physics3d
