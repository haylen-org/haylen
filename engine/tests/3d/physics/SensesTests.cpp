#include <gtest/gtest.h>

#include <cmath>
#include <memory>
#include <numbers>
#include <stdexcept>
#include <string>
#include <vector>

#include "3d/physics/jolt/Backend3D.hpp"
#include "haylen/3d/physics/Hearing3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/physics/Senses3D.hpp"
#include "haylen/3d/physics/Sight3D.hpp"
#include "haylen/core/JobSystem.hpp"
#include "support/AllocationTracker.hpp"

namespace haylen::physics3d {

// Steps worlds with the senses of agents and checks what their perceptions hold: bodies in the cone of a sight and out of it, lines of sight that a wall blocks, targets lost at the edge of the reach, noises in range and out of it, muffled and blocked by walls, forgetting with the time of the world, and a thousand sights that look in every step without allocating.
class PhysicsSenses3DTest : public ::testing::Test {
  protected:
    static constexpr float kStep = 1.0F / 60.0F;
    static constexpr std::uint32_t kPlayers = 2;

    [[nodiscard]] std::shared_ptr<const CollisionShape3D> box(math::Vec3 size) const {
        return backend->createShape({.geometry = CollisionShape3D::Box{.size = size}});
    }

    // A guard of one meter at the origin, which looks along negative z by default.
    [[nodiscard]] Body3D addGuard(PhysicsWorld3D& world, math::Vec3 position = {}) const {
        return world.addBody({.type = Body3D::Type::Kinematic, .shape = box({1.0F, 1.0F, 1.0F}), .position = position});
    }

    [[nodiscard]] Body3D addPlayer(PhysicsWorld3D& world, math::Vec3 position) const {
        return world.addBody({.type = Body3D::Type::Kinematic, .shape = box({1.0F, 2.0F, 1.0F}), .position = position, .filter = {.category = kPlayers}});
    }

    [[nodiscard]] Body3D addWall(PhysicsWorld3D& world, math::Vec3 position) const {
        return world.addBody({.type = Body3D::Type::Static, .shape = box({6.0F, 4.0F, 0.5F}), .position = position});
    }

    [[nodiscard]] static std::vector<ai::PerceptionChange> changesOf(const ai::Perception& perception) {
        std::vector<ai::PerceptionChange> changes;
        for (const ai::Perception::Event& event : perception.getEvents()) {
            changes.push_back(event.change);
        }

        return changes;
    }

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

TEST_F(PhysicsSenses3DTest, SeesTheBodiesInItsConeWithAClearLine) {
    PhysicsWorld3D world({}, backend);
    Senses3D senses(world);
    const Body3D guard = addGuard(world);
    Body3D player = addPlayer(world, {0.0F, 0.0F, -10.0F});
    Sight3D sight(senses, {.body = guard, .angle = std::numbers::pi_v<float> * 0.5F, .range = 15.0F, .mask = kPlayers});

    world.step(kStep);
    ASSERT_EQ(sight.getVisible().size(), 1U);
    EXPECT_EQ(sight.getVisible()[0], player);
    const ai::Perception& perception = *sight.getPerception();
    EXPECT_EQ(changesOf(perception), std::vector<ai::PerceptionChange>{ai::PerceptionChange::Perceived});
    ASSERT_NE(perception.findBody(player.getId()), nullptr);
    EXPECT_EQ(perception.findBody(player.getId())->team, kPlayers);
    EXPECT_EQ(perception.findBody(player.getId())->sense, ai::Sense::Sight);

    // Behind the guard, out of its cone of 90 degrees.
    player.setPosition({0.0F, 0.0F, 10.0F});
    world.step(kStep);
    EXPECT_TRUE(sight.getVisible().empty());
    EXPECT_EQ(changesOf(perception), std::vector<ai::PerceptionChange>{ai::PerceptionChange::Lost});
    EXPECT_NEAR(perception.findBody(player.getId())->position.z, -10.0F, 1.0e-3F);

    // At the edge of the cone the player is in view, and just past it out of view.
    player.setPosition({9.0F, 0.0F, -10.0F});
    world.step(kStep);
    EXPECT_EQ(sight.getVisible().size(), 1U);
    player.setPosition({11.0F, 0.0F, -10.0F});
    world.step(kStep);
    EXPECT_TRUE(sight.getVisible().empty());
}

TEST_F(PhysicsSenses3DTest, LosesSightBehindAWallAndPastTheLoseRange) {
    PhysicsWorld3D world({}, backend);
    Senses3D senses(world);
    const Body3D guard = addGuard(world);
    Body3D player = addPlayer(world, {0.0F, 0.0F, -10.0F});
    Body3D wall = addWall(world, {0.0F, 0.0F, -5.0F});
    Sight3D sight(senses, {.body = guard, .range = 15.0F, .loseRange = 18.0F, .mask = kPlayers});

    world.step(kStep);
    EXPECT_TRUE(sight.getVisible().empty());
    EXPECT_TRUE(sight.getPerception()->getRecords().empty());

    wall.remove();
    world.step(kStep);
    EXPECT_EQ(sight.getVisible().size(), 1U);

    // Once in view, the player stays in view until it passes the lose range.
    player.setPosition({0.0F, 0.0F, -17.0F});
    world.step(kStep);
    EXPECT_EQ(sight.getVisible().size(), 1U);
    player.setPosition({0.0F, 0.0F, -19.0F});
    world.step(kStep);
    EXPECT_TRUE(sight.getVisible().empty());
    player.setPosition({0.0F, 0.0F, -17.0F});
    world.step(kStep);
    EXPECT_TRUE(sight.getVisible().empty());

    // Only the categories of the mask are seen.
    player.setPosition({0.0F, 0.0F, -5.0F});
    sight.setMask(1);
    world.step(kStep);
    EXPECT_TRUE(sight.getVisible().empty());
}

TEST_F(PhysicsSenses3DTest, HearsNoisesWithinItsRangeAndTheirs) {
    PhysicsWorld3D world({}, backend);
    Senses3D senses(world);
    const Body3D guard = addGuard(world);
    Body3D player = addPlayer(world, {0.0F, 0.0F, 8.0F});
    Hearing3D hearing(senses, {.body = guard, .range = 20.0F});
    const ai::Perception& perception = *hearing.getPerception();

    senses.reportNoise({.position = {0.0F, 0.0F, 8.0F}, .range = 16.0F, .loudness = 0.8F, .source = player});
    world.step(kStep);
    ASSERT_EQ(changesOf(perception), std::vector<ai::PerceptionChange>{ai::PerceptionChange::Perceived});
    const ai::Perception::Record* record = perception.findBody(player.getId());
    ASSERT_NE(record, nullptr);
    EXPECT_EQ(record->sense, ai::Sense::Hearing);
    EXPECT_NEAR(record->strength, 0.4F, 1.0e-4F);
    EXPECT_EQ(record->team, kPlayers);

    // A noise that fades before it reaches the guard and a noise past the range of the guard are not heard.
    senses.reportNoise({.position = {0.0F, 0.0F, 8.0F}, .range = 6.0F, .loudness = 1.0F, .source = player});
    senses.reportNoise({.position = {0.0F, 0.0F, 25.0F}, .range = 100.0F, .loudness = 1.0F, .source = std::nullopt, .team = std::nullopt});
    world.step(kStep);
    EXPECT_TRUE(perception.getEvents().empty());

    // A noise without a body is perceived as the unknown target, and a team out of the mask is not heard, also when the body of the noise ends before the step.
    senses.reportNoise({.position = {0.0F, 0.0F, 5.0F}, .range = 10.0F, .loudness = 1.0F, .source = std::nullopt, .team = std::nullopt});
    hearing.setMask(1);
    senses.reportNoise({.position = {0.0F, 0.0F, 5.0F}, .range = 10.0F, .loudness = 1.0F, .source = player});
    player.remove();
    world.step(kStep);
    ASSERT_EQ(perception.getEvents().size(), 1U);
    EXPECT_EQ(perception.getEvents()[0].record.target, ai::Perception::kUnknownTarget);
}

TEST_F(PhysicsSenses3DTest, MufflesAndBlocksNoisesBehindWalls) {
    PhysicsWorld3D world({}, backend);
    Senses3D senses(world);
    const Body3D guard = addGuard(world);
    const Body3D player = addPlayer(world, {0.0F, 0.0F, -10.0F});
    static_cast<void>(addWall(world, {0.0F, 0.0F, -5.0F}));
    Hearing3D hearing(senses, {.body = guard, .range = 30.0F, .occlusion = 0.5F});
    const ai::Perception& perception = *hearing.getPerception();

    senses.reportNoise({.position = {0.0F, 0.0F, -10.0F}, .range = 20.0F, .loudness = 1.0F, .source = player});
    world.step(kStep);
    ASSERT_NE(perception.findBody(player.getId()), nullptr);
    EXPECT_NEAR(perception.findBody(player.getId())->strength, 0.25F, 1.0e-4F);

    hearing.setOcclusion(1.0F);
    senses.reportNoise({.position = {0.0F, 0.0F, -10.0F}, .range = 20.0F, .loudness = 1.0F, .source = player});
    world.step(kStep);
    EXPECT_TRUE(perception.getEvents().empty());
}

TEST_F(PhysicsSenses3DTest, SharesOnePerceptionAndForgetsWithTheTimeOfTheWorld) {
    PhysicsWorld3D world({}, backend);
    Senses3D senses(world);
    const Body3D guard = addGuard(world);
    const Body3D player = addPlayer(world, {0.0F, 0.0F, -10.0F});
    auto memory = std::make_shared<ai::Perception>(ai::Perception::Options{.forgetAfter = 0.5F, .maxRecords = 8});
    Sight3D sight(senses, {.body = guard, .perception = memory, .mask = kPlayers});
    Hearing3D hearing(senses, {.body = guard, .perception = memory});

    world.step(kStep);
    ASSERT_NE(memory->findBody(player.getId()), nullptr);
    sight.setEnabled(false);
    world.step(kStep);
    EXPECT_EQ(changesOf(*memory), std::vector<ai::PerceptionChange>{ai::PerceptionChange::Lost});

    int steps = 0;
    while (memory->findBody(player.getId()) != nullptr && steps < 120) {
        world.step(kStep);
        ++steps;
    }
    EXPECT_GE(steps, 28);
    EXPECT_LE(steps, 32);
    EXPECT_EQ(senses.getPerceptions().size(), 1U);
}

TEST_F(PhysicsSenses3DTest, LooksWithAThousandSightsInEveryStepWithoutAllocating) {
    core::JobSystem jobs{[](const std::string& error) { FAIL() << error; }};
    PhysicsWorld3D world({}, backend, &jobs);
    Senses3D senses(world);
    std::vector<std::unique_ptr<Sight3D>> sights;
    for (int row = 0; row < 25; ++row) {
        for (int column = 0; column < 40; ++column) {
            const Body3D body = addGuard(world, {static_cast<float>(column) * 3.0F, 0.0F, static_cast<float>(row) * 3.0F});
            sights.push_back(std::make_unique<Sight3D>(senses, Sight3D::Options{.body = body, .range = 10.0F}));
        }
    }
    world.step(kStep);
    world.step(kStep);

    const test::AllocationTracker tracker;
    world.step(kStep);
    EXPECT_EQ(tracker.getTotal(), 0U);
    EXPECT_FALSE(sights[500]->getVisible().empty());
}

TEST_F(PhysicsSenses3DTest, DrawsTheConeAndRefusesOptionsOutOfTheirRange) {
    PhysicsWorld3D world({}, backend);
    Senses3D senses(world);
    const Body3D guard = addGuard(world);
    static_cast<void>(addPlayer(world, {0.0F, 0.0F, -5.0F}));
    Sight3D sight(senses, {.body = guard, .angle = std::numbers::pi_v<float> * 0.5F, .range = 10.0F});
    world.step(kStep);

    std::vector<math::Segment3D> lines;
    sight.getDebugLines(lines, 8);
    ASSERT_EQ(lines.size(), 8U + 4U + 1U);
    EXPECT_NEAR(math::Vec3::distance(lines[8].start, lines[8].end), 10.0F, 1.0e-3F);

    EXPECT_EQ(refusal<std::invalid_argument>([&] { sight.setAngle(0.0F); }), "The angle of a 3D sight must be a number of radians above 0 and at most two pi.");
    EXPECT_EQ(refusal<std::invalid_argument>([&] { sight.setLoseRange(5.0F); }), "The lose range of a 3D sight must be a finite number of meters at or above its range.");
    EXPECT_EQ(refusal<std::invalid_argument>([&] { sight.setForward({}); }), "The forward direction of a 3D sight must be a vector of finite numbers that is not zero.");
    EXPECT_EQ(refusal<std::invalid_argument>([&] { senses.reportNoise({.position = {}, .range = 0.0F, .loudness = 1.0F, .source = std::nullopt, .team = std::nullopt}); }), "The range of a noise must be a finite number of meters above zero.");

    PhysicsWorld3D other({}, backend);
    const Body3D stranger = addGuard(other);
    EXPECT_EQ(refusal<std::invalid_argument>([&] { Hearing3D hearing(senses, {.body = stranger}); }), "The body of a 3D hearing must be a live body of the world of its senses.");

    senses.remove();
    EXPECT_FALSE(sight.isValid());
    EXPECT_EQ(refusal<std::logic_error>([&] { senses.reportNoise({}); }), "The senses of the 3D physics world were destroyed.");
}

} // namespace haylen::physics3d
