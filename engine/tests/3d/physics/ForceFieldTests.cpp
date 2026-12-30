#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "3d/physics/jolt/Backend3D.hpp"
#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/3d/physics/ForceField3D.hpp"
#include "haylen/3d/physics/Grabber3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/math/GerstnerWaves3D.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Obb3D.hpp"
#include "haylen/math/Quat.hpp"
#include "support/AllocationTracker.hpp"

namespace haylen::physics3d {

class ForceField3DTest : public ::testing::Test {
  protected:
    static constexpr float kStep = 1.0F / 60.0F;

    static void run(PhysicsWorld3D& world, int steps) {
        for (int step = 0; step < steps; ++step) {
            world.step(kStep);
        }
    }

    // A crate of wood half as dense as water, which floats with half of it under the surface.
    [[nodiscard]] Body3D addCrate(PhysicsWorld3D& world, math::Vec3 position) const {
        return world.addBody({.shape = backend->createShape({.geometry = CollisionShape3D::Box{.size = {1.0F, 1.0F, 1.0F}}, .density = 500.0F}), .position = position, .sleepEnabled = false});
    }

    // A boat with a floor of ballast between two tanks of air and two thin side walls, which floats with its floor under the water line and its tanks high above it.
    [[nodiscard]] Body3D addBoat(PhysicsWorld3D& world, math::Vec3 position) const {
        CollisionShape3D::StaticCompound parts;
        parts.children.push_back({.shape = backend->createShape({.geometry = CollisionShape3D::Box{.size = {1.4F, 0.1F, 1.0F}}, .density = 2500.0F}), .position = {0.0F, -0.2F, 0.0F}});
        parts.children.push_back({.shape = backend->createShape({.geometry = CollisionShape3D::Box{.size = {0.3F, 0.7F, 1.0F}}, .density = 100.0F}), .position = {-0.85F, 0.1F, 0.0F}});
        parts.children.push_back({.shape = backend->createShape({.geometry = CollisionShape3D::Box{.size = {0.3F, 0.7F, 1.0F}}, .density = 100.0F}), .position = {0.85F, 0.1F, 0.0F}});
        parts.children.push_back({.shape = backend->createShape({.geometry = CollisionShape3D::Box{.size = {1.4F, 0.4F, 0.05F}}, .density = 500.0F}), .position = {0.0F, 0.05F, -0.475F}});
        parts.children.push_back({.shape = backend->createShape({.geometry = CollisionShape3D::Box{.size = {1.4F, 0.4F, 0.05F}}, .density = 500.0F}), .position = {0.0F, 0.05F, 0.475F}});
        return world.addBody({.shape = backend->createShape({.geometry = parts}), .position = position, .sleepEnabled = false});
    }

    // A sea whose surface rests at a height of zero.
    [[nodiscard]] static ForceField3D::Options sea() {
        return {.kind = ForceField3D::Kind::Buoyancy, .position = {0.0F, -5.0F, 0.0F}, .size = {60.0F, 10.0F, 60.0F}, .linearDrag = 0.5F, .angularDrag = 0.05F};
    }

    // Returns the message of the `std::invalid_argument` that the call throws, or an empty text when it throws none.
    template <typename Call> static std::string refusal(Call call) {
        try {
            call();
        } catch (const std::invalid_argument& error) {
            return error.what();
        }

        return {};
    }

    std::shared_ptr<jolt::Backend3D> backend = std::make_shared<jolt::Backend3D>();
};

TEST_F(ForceField3DTest, BobsAFloatingCrateOnTheWaves) {
    PhysicsWorld3D world({}, backend);
    const Body3D crate = addCrate(world, {0.0F, 0.0F, 0.0F});
    ForceField3D::Options options = sea();
    options.waves = math::GerstnerWaves3D({{.direction = {1.0F, 0.0F}, .wavelength = 20.0F, .amplitude = 0.6F, .steepness = 0.3F}});
    ForceField3D water(world, options);
    run(world, 120);

    float lowest = crate.getPosition().y;
    float highest = lowest;
    for (int step = 0; step < 300; ++step) {
        world.step(kStep);
        lowest = std::min(lowest, crate.getPosition().y);
        highest = std::max(highest, crate.getPosition().y);
    }

    EXPECT_GT(highest - lowest, 0.6F);
    EXPECT_NEAR(water.getTime(), 7.0F, 1.0e-3F);
    const ForceField3D::Surface surface = water.getSurface({3.0F, 10.0F, -2.0F});
    const math::GerstnerWaves3D::Sample sample = options.waves.sample({3.0F, -2.0F}, water.getTime());
    EXPECT_NEAR(surface.point.y, sample.height, 1.0e-4F);
    EXPECT_NEAR(surface.velocity.y, sample.velocity.y, 1.0e-4F);
    EXPECT_TRUE(water.contains({3.0F, sample.height - 0.01F, -2.0F}));
    EXPECT_FALSE(water.contains({3.0F, sample.height + 0.01F, -2.0F}));
}

// A plank of four meters spans two waves of two meters, so it rides their average and stays level, where the slope of the water under its center alone would tip it by up to 17 degrees.
TEST_F(ForceField3DTest, LevelsAPlankOverWavesShorterThanItself) {
    PhysicsWorld3D world({}, backend);
    const Body3D plank = world.addBody({.shape = backend->createShape({.geometry = CollisionShape3D::Box{.size = {4.0F, 0.2F, 1.0F}}, .density = 500.0F}), .position = {0.0F, 0.0F, 0.0F}, .sleepEnabled = false});
    ForceField3D::Options options = sea();
    options.waves = math::GerstnerWaves3D({{.direction = {1.0F, 0.0F}, .wavelength = 2.0F, .amplitude = 0.1F}});
    ForceField3D water(world, options);

    float lowestUp = 1.0F;
    float deepest = 0.0F;
    for (int step = 0; step < 600; ++step) {
        world.step(kStep);
        lowestUp = std::min(lowestUp, plank.getRotation().rotate({0.0F, 1.0F, 0.0F}).y);
        deepest = std::max(deepest, std::abs(plank.getPosition().y));
    }

    EXPECT_GT(lowestUp, std::cos(math::Math::radians(4.0F)));
    EXPECT_LT(deepest, 0.3F);
}

// A river runs faster in its middle than along its banks, which a flow map of three rows gives it.
TEST_F(ForceField3DTest, CarriesBodiesAlongTheCurrentOfItsFlowMap) {
    PhysicsWorld3D world({}, backend);
    const Body3D bank = addCrate(world, {-2.0F, 0.0F, -28.0F});
    const Body3D middle = addCrate(world, {-2.0F, 0.0F, 0.0F});
    ForceField3D::Options river = sea();
    river.flowMap = {{0.0F, 0.0F}, {0.0F, 0.0F}, {0.0F, 0.0F}, {2.0F, 0.0F}, {0.0F, 0.0F}, {0.0F, 0.0F}};
    river.flowMapColumns = 2;
    const ForceField3D water(world, river);
    EXPECT_NEAR(water.getSurface({0.0F, 0.0F, 0.0F}).velocity.x, 1.0F, 1.0e-5F);
    run(world, 240);

    EXPECT_GT(middle.getPosition().x - (-2.0F), 1.0F);
    EXPECT_LT(bank.getPosition().x - (-2.0F), 0.3F);

    ForceField3D::Options uneven = sea();
    uneven.flowMap = {{1.0F, 0.0F}, {1.0F, 0.0F}, {1.0F, 0.0F}};
    uneven.flowMapColumns = 2;
    EXPECT_EQ(refusal([&] { static_cast<void>(ForceField3D(world, uneven)); }), "The flow map of a 3D force field holds finite velocities that fill rows of \"flowMapColumns\" each.");
}

// The hold of a boat keeps the water out, so a crate in it rides the hull instead of floating out of it, while the hull itself floats.
TEST_F(ForceField3DTest, KeepsTheWaterOutOfItsExclusions) {
    PhysicsWorld3D world({}, backend);
    const Body3D hull = addCrate(world, {10.0F, 0.0F, 0.0F});
    const Body3D dry = addCrate(world, {0.0F, -1.0F, 0.0F});
    const Body3D wet = addCrate(world, {-10.0F, -1.0F, 0.0F});
    ForceField3D::Options harbor = sea();
    harbor.exclusions = {{.position = {0.0F, -2.0F, 0.0F}, .size = {4.0F, 4.0F, 4.0F}}, {.body = hull, .size = {2.0F, 2.0F, 2.0F}}};
    const ForceField3D water(world, harbor);
    run(world, 30);

    EXPECT_LT(dry.getPosition().y, -1.5F);
    EXPECT_GT(wet.getPosition().y, -0.9F);
    EXPECT_GT(hull.getPosition().y, -0.5F);

    PhysicsWorld3D other({}, backend);
    const Body3D stranger = addCrate(other, {});
    ForceField3D::Options foreign = sea();
    foreign.exclusions = {{.body = stranger}};
    EXPECT_EQ(refusal([&] { static_cast<void>(ForceField3D(world, foreign)); }), "An exclusion of a 3D force field moves with a live body of its own world.");
}

// The boxes of the exclusions, which the water surface of the renderer cuts away, lie where the field keeps the water out: a fixed one where it was placed and one of a body moved and turned with that body, while the exclusion of a removed body leaves the list.
TEST_F(ForceField3DTest, ReadsTheBoxesOfItsExclusionsWhereTheyLieNow) {
    PhysicsWorld3D world({}, backend);
    const math::Quat turn = math::Quat::fromAxisAngle(math::Vec3::up(), math::Math::kPi * 0.5F);
    Body3D hull = world.addBody({.shape = backend->createShape({.geometry = CollisionShape3D::Box{.size = {2.0F, 1.0F, 1.0F}}, .density = 500.0F}), .position = {4.0F, 3.0F, 0.0F}, .rotation = turn, .gravityScale = 0.0F});
    ForceField3D::Options harbor = sea();
    harbor.exclusions = {{.position = {0.0F, -2.0F, 0.0F}, .size = {4.0F, 2.0F, 6.0F}}, {.body = hull, .position = {0.5F, 0.25F, 0.0F}, .size = {1.0F, 0.5F, 0.8F}}};
    ForceField3D water(world, harbor);

    std::vector<math::Obb3D> boxes{math::Obb3D{}};
    water.readExclusionBoxes(boxes);
    ASSERT_EQ(boxes.size(), 2U);
    EXPECT_NEAR(boxes[0].center.y, -2.0F, 1.0e-5F);
    EXPECT_NEAR(boxes[0].halfExtents.z, 3.0F, 1.0e-5F);

    // The body turns a quarter around up, so the point half a meter along its x lies half a meter along the negative z of the world.
    const math::Obb3D& hold = boxes[1];
    EXPECT_NEAR(hold.center.x, 4.0F, 1.0e-4F);
    EXPECT_NEAR(hold.center.y, 3.25F, 1.0e-4F);
    EXPECT_NEAR(hold.center.z, -0.5F, 1.0e-4F);
    EXPECT_NEAR(hold.halfExtents.x, 0.5F, 1.0e-5F);
    EXPECT_TRUE(hold.contains({4.0F, 3.25F, -0.9F}));
    EXPECT_FALSE(hold.contains({4.0F, 3.25F, 0.1F}));

    hull.setPosition({-4.0F, 3.0F, 0.0F});
    water.readExclusionBoxes(boxes);
    ASSERT_EQ(boxes.size(), 2U);
    EXPECT_NEAR(boxes[1].center.x, -4.0F, 1.0e-4F);

    hull.remove();
    water.readExclusionBoxes(boxes);
    ASSERT_EQ(boxes.size(), 1U);
    EXPECT_NEAR(boxes[0].center.y, -2.0F, 1.0e-5F);

    // The field still takes a change once the body of an exclusion left.
    harbor.density = 900.0F;
    water.setOptions(harbor);
    EXPECT_EQ(water.getOptions().exclusions.size(), 1U);
}

TEST_F(ForceField3DTest, LetsWhatSleepsInItsWaterFallOnceItIsDestroyed) {
    PhysicsWorld3D world({}, backend);
    ForceField3D water(world, sea());
    Body3D crate = world.addBody({.shape = backend->createShape({.geometry = CollisionShape3D::Box{.size = {1.0F, 1.0F, 1.0F}}, .density = 500.0F})});
    run(world, 10);
    crate.setAwake(false);
    water.remove();
    run(world, 60);
    EXPECT_LT(crate.getPosition().y, -2.0F);
}

// A hand that grabs a boat by the top of a tank and drags it two meters across the sea pulls it as calmly as on land: the boat follows the hand, stays upright with its dry hold over the waves and stops without a tremble once the hand holds still, so buoyancy and the spring of the hand never feed each other.
TEST_F(ForceField3DTest, FollowsAHandThatDragsABoatAcrossTheWavesWithoutTrembling) {
    for (const float amplitude : {0.0F, 0.15F}) {
        PhysicsWorld3D world({}, backend);
        const Body3D boat = addBoat(world, {0.0F, 0.0F, 0.0F});
        ForceField3D::Options harbor = sea();
        harbor.waves = math::GerstnerWaves3D({{.direction = {1.0F, 0.0F}, .wavelength = 8.0F, .amplitude = amplitude, .steepness = 0.3F}, {.direction = {-1.0F, 0.3F}, .wavelength = 2.5F, .amplitude = amplitude * 0.27F}});
        harbor.exclusions = {{.body = boat, .position = {0.0F, 0.1F, 0.0F}, .size = {1.4F, 0.5F, 0.9F}}};
        const ForceField3D water(world, harbor);
        run(world, 120);

        Grabber3D hand(world, {.strength = 40.0F});
        const math::Vec3 top = boat.getPosition() + boat.getRotation().rotate({0.85F, 0.45F, 0.0F});
        hand.grab(boat, top);
        float lowestUp = 1.0F;
        float fastest = 0.0F;
        for (int step = 1; step <= 120; ++step) {
            hand.moveTo(top + math::Vec3{2.0F * static_cast<float>(step) / 120.0F, 0.0F, 0.0F});
            world.step(kStep);
            lowestUp = std::min(lowestUp, boat.getRotation().rotate(math::Vec3::up()).y);
            fastest = std::max(fastest, boat.getLinearVelocity().getLength());
        }

        run(world, 60);
        float shake = 0.0F;
        math::Vec3 before = boat.getLinearVelocity();
        for (int step = 0; step < 60; ++step) {
            world.step(kStep);
            lowestUp = std::min(lowestUp, boat.getRotation().rotate(math::Vec3::up()).y);
            const math::Vec3 velocity = boat.getLinearVelocity();
            shake = std::max(shake, (velocity - before).getLength() / kStep);
            before = velocity;
        }

        SCOPED_TRACE(amplitude);
        EXPECT_LT((hand.getHandle() - hand.getTarget()).getLength(), 0.25F);
        EXPECT_GT(lowestUp, std::cos(math::Math::radians(20.0F)));
        EXPECT_LT(fastest, 3.0F);
        EXPECT_LT(shake, 5.0F);
    }
}

TEST_F(ForceField3DTest, FloatsBodiesOnWavesCurrentsAndExclusionsWithoutAllocating) {
    PhysicsWorld3D world({}, backend);
    const Body3D hull = addCrate(world, {0.0F, 0.0F, 0.0F});
    const Body3D other = addCrate(world, {3.0F, 0.0F, 0.0F});
    ForceField3D::Options options = sea();
    options.waves = math::GerstnerWaves3D({{.wavelength = 15.0F, .amplitude = 0.4F}, {.direction = {0.3F, 1.0F}, .wavelength = 6.0F, .amplitude = 0.1F}});
    options.flowMap = {{0.5F, 0.0F}, {1.0F, 0.0F}, {0.5F, 0.0F}, {1.0F, 0.0F}};
    options.flowMapColumns = 2;
    options.exclusions = {{.body = hull, .size = {0.5F, 0.5F, 0.5F}}};
    const ForceField3D water(world, options);
    run(world, 30);

    const test::AllocationTracker tracker;
    run(world, 30);
    EXPECT_EQ(tracker.getTotal(), 0U);
    EXPECT_EQ(water.getBodyCount(), 2U);
    EXPECT_GT(other.getPosition().x, 3.0F);
}

} // namespace haylen::physics3d
