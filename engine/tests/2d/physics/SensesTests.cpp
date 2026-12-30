#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <numbers>
#include <stdexcept>
#include <string>
#include <vector>

#include "2d/physics/box2d/Backend2D.hpp"
#include "haylen/2d/graphics/DebugDraw2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/Hearing2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/2d/physics/Senses2D.hpp"
#include "haylen/2d/physics/Sight2D.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "support/AllocationTracker.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::physics2d {

// Steps 2D worlds with the senses of agents in world units and checks what their perceptions hold: bodies in the cone of a sight and behind walls, noises heard, muffled and out of range, the drawing of the cones and a thousand sights that look without allocating.
class Senses2DTest : public ::testing::Test {
  protected:
    static constexpr float kStep = 1.0F / 60.0F;
    static constexpr std::uint32_t kPlayers = 2;

    // A guard of 20 units, which looks along positive x by default.
    [[nodiscard]] static Body2D addGuard(PhysicsWorld2D& world, math::Vec2 position = {}) {
        return world.addBody({.type = Body2D::Type::Kinematic, .shape = CollisionShape2D::make(CollisionShape2D::Box{{20.0F, 20.0F}}), .position = position});
    }

    [[nodiscard]] static Body2D addPlayer(PhysicsWorld2D& world, math::Vec2 position) {
        return world.addBody({.type = Body2D::Type::Kinematic, .shape = CollisionShape2D::make(CollisionShape2D::Box{{20.0F, 40.0F}}), .filter = {.category = kPlayers}, .position = position});
    }

    [[nodiscard]] static Body2D addWall(PhysicsWorld2D& world, math::Vec2 position) {
        return world.addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(CollisionShape2D::Box{{10.0F, 200.0F}}), .position = position});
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

    std::shared_ptr<box2d::Backend2D> backend = std::make_shared<box2d::Backend2D>();
};

TEST_F(Senses2DTest, SeesTheBodiesInItsConeWithAClearLine) {
    PhysicsWorld2D world({.gravity = {}}, backend);
    Senses2D senses(world);
    const Body2D guard = addGuard(world);
    Body2D player = addPlayer(world, {200.0F, 0.0F});
    Sight2D sight(senses, {.body = guard, .angle = std::numbers::pi_v<float> * 0.5F, .range = 300.0F, .mask = kPlayers});

    world.step(kStep);
    ASSERT_EQ(sight.getVisible().size(), 1U);
    EXPECT_EQ(sight.getVisible()[0], player);
    const ai::Perception& perception = *sight.getPerception();
    EXPECT_EQ(changesOf(perception), std::vector<ai::PerceptionChange>{ai::PerceptionChange::Perceived});
    ASSERT_NE(perception.findBody(player.getId()), nullptr);
    EXPECT_EQ(perception.findBody(player.getId())->team, kPlayers);
    EXPECT_NEAR(perception.findBody(player.getId())->position.x, 200.0F, 0.1F);

    // Behind the guard, and then in front of it behind a wall.
    player.setTransform({-200.0F, 0.0F}, 0.0F);
    world.step(kStep);
    EXPECT_TRUE(sight.getVisible().empty());
    EXPECT_EQ(changesOf(perception), std::vector<ai::PerceptionChange>{ai::PerceptionChange::Lost});

    player.setTransform({200.0F, 0.0F}, 0.0F);
    static_cast<void>(addWall(world, {100.0F, 0.0F}));
    world.step(kStep);
    EXPECT_TRUE(sight.getVisible().empty());

    // The sight turns with its body.
    Sight2D upward(senses, {.body = guard, .angle = 1.0F, .range = 300.0F, .forward = {0.0F, 1.0F}, .mask = kPlayers});
    player.setTransform({0.0F, 150.0F}, 0.0F);
    world.step(kStep);
    EXPECT_EQ(upward.getVisible().size(), 1U);
}

TEST_F(Senses2DTest, HearsMufflesAndBlocksNoises) {
    PhysicsWorld2D world({.gravity = {}}, backend);
    Senses2D senses(world);
    const Body2D guard = addGuard(world);
    const Body2D player = addPlayer(world, {200.0F, 0.0F});
    Hearing2D hearing(senses, {.body = guard, .range = 500.0F});
    const ai::Perception& perception = *hearing.getPerception();

    senses.reportNoise({.position = {200.0F, 0.0F}, .range = 400.0F, .loudness = 1.0F, .source = player, .team = std::nullopt});
    senses.reportNoise({.position = {300.0F, 0.0F}, .range = 100.0F, .loudness = 1.0F, .source = std::nullopt, .team = std::nullopt});
    world.step(kStep);
    ASSERT_EQ(perception.getEvents().size(), 1U);
    EXPECT_NEAR(perception.findBody(player.getId())->strength, 0.5F, 1.0e-4F);
    EXPECT_EQ(perception.findBody(player.getId())->team, kPlayers);

    static_cast<void>(addWall(world, {100.0F, 0.0F}));
    hearing.setOcclusion(0.5F);
    senses.reportNoise({.position = {200.0F, 0.0F}, .range = 400.0F, .loudness = 1.0F, .source = player, .team = std::nullopt});
    world.step(kStep);
    EXPECT_NEAR(perception.findBody(player.getId())->strength, 0.25F, 1.0e-4F);

    hearing.setOcclusion(1.0F);
    senses.reportNoise({.position = {200.0F, 0.0F}, .range = 400.0F, .loudness = 1.0F, .source = player, .team = std::nullopt});
    world.step(kStep);
    EXPECT_TRUE(perception.getEvents().empty());
}

TEST_F(Senses2DTest, RestsWhileItsBodyIsOff) {
    PhysicsWorld2D world({.gravity = {}}, backend);
    Senses2D senses(world);
    Body2D guard = addGuard(world);
    const Body2D player = addPlayer(world, {200.0F, 0.0F});
    const Sight2D sight(senses, {.body = guard, .range = 300.0F, .mask = kPlayers});
    const Hearing2D hearing(senses, {.body = guard, .range = 500.0F});
    world.step(kStep);
    ASSERT_EQ(sight.getVisible().size(), 1U);

    guard.setEnabled(false);
    senses.reportNoise({.position = {200.0F, 0.0F}, .range = 400.0F, .source = player, .team = std::nullopt});
    world.step(kStep);
    EXPECT_TRUE(sight.getVisible().empty());
    EXPECT_EQ(changesOf(*sight.getPerception()), std::vector<ai::PerceptionChange>{ai::PerceptionChange::Lost});
    EXPECT_TRUE(hearing.getPerception()->getEvents().empty());

    guard.setEnabled(true);
    world.step(kStep);
    EXPECT_EQ(sight.getVisible().size(), 1U);
}

TEST_F(Senses2DTest, DrawsTheConeAndTheLinesToTheBodiesInView) {
    test::EngineFixture fixture;
    PhysicsWorld2D world({.gravity = {}}, backend);
    Senses2D senses(world);
    const Body2D guard = addGuard(world);
    Body2D player = addPlayer(world, {200.0F, 0.0F});
    Sight2D sight(senses, {.body = guard, .range = 300.0F});
    world.step(kStep);

    // clang-format off
    fixture.engine().getService<core::SceneManager>().push(std::make_shared<test::DrawingScene>([&sight](haylen::core::Engine& engine) {
        graphics2d::Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
        renderer.beginWorld(haylen::graphics2d::Camera2D{});
        graphics2d::DebugDraw2D drawing(renderer, *engine.getService<haylen::text::FontLibrary>().getDefaultFamily(), {.layer = 10});
        sight.debugDraw(drawing.getClient());
    }));
    // clang-format on
    // The line to the thief adds to what the cone draws.
    // clang-format off
    const auto drawn = [&fixture] {
        const graphics2d::Renderer2D::Stats stats = fixture.engine().getService<haylen::graphics2d::Renderer2D>().getStats();
        return stats.vertices + stats.instances;
    };
    // clang-format on
    fixture.frames(1);
    const std::size_t seeing = drawn();
    EXPECT_GT(seeing, 0U);

    player.setTransform({-200.0F, 0.0F}, 0.0F);
    world.step(kStep);
    fixture.frames(1);
    EXPECT_LT(drawn(), seeing);
}

TEST_F(Senses2DTest, LooksWithAThousandSightsInEveryStepWithoutAllocating) {
    test::EngineFixture fixture;
    PhysicsWorld2D world({.gravity = {}}, backend, &fixture.engine().getJobs());
    Senses2D senses(world);
    std::vector<std::unique_ptr<Sight2D>> sights;
    for (int row = 0; row < 25; ++row) {
        for (int column = 0; column < 40; ++column) {
            const Body2D body = addGuard(world, {static_cast<float>(column) * 60.0F, static_cast<float>(row) * 60.0F});
            sights.push_back(std::make_unique<Sight2D>(senses, Sight2D::Options{.body = body, .range = 200.0F}));
        }
    }
    world.step(kStep);
    world.step(kStep);

    const test::AllocationTracker tracker;
    world.step(kStep);
    EXPECT_EQ(tracker.getTotal(), 0U);
    EXPECT_FALSE(sights[500]->getVisible().empty());
}

TEST_F(Senses2DTest, RefusesOptionsOutOfTheirRange) {
    PhysicsWorld2D world({.gravity = {}}, backend);
    Senses2D senses(world);
    const Body2D guard = addGuard(world);
    EXPECT_EQ(refusal<std::invalid_argument>([&] { Sight2D sight(senses, {.body = guard, .range = 0.0F}); }), "The range of a 2D sight must be a finite number of world units above zero.");
    EXPECT_EQ(refusal<std::invalid_argument>([&] { Hearing2D hearing(senses, {.body = guard, .occlusion = 2.0F}); }), "The occlusion of a 2D hearing must be a number from 0 to 1.");
    EXPECT_EQ(refusal<std::invalid_argument>([&] { senses.reportNoise({.position = {}, .range = 10.0F, .loudness = -1.0F, .source = std::nullopt, .team = std::nullopt}); }), "The loudness of a noise must be a number from 0 to 1.");

    PhysicsWorld2D other({.gravity = {}}, backend);
    const Body2D stranger = addGuard(other);
    EXPECT_EQ(refusal<std::invalid_argument>([&] { Sight2D sight(senses, {.body = stranger}); }), "The body of a 2D sight must be a live body of the world of its senses.");
}

} // namespace haylen::physics2d
