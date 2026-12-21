#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/2d/physics/CollisionCategories2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/PathPredictor2D.hpp"
#include "haylen/2d/physics/World2D.hpp"
#include "haylen/2d/physics/WorldSettings2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::physics2d {

class WorldTuningTest : public ::testing::Test {
  protected:
    // Reads a `physics2d` section of `haylen.json` into settings and categories, and returns the sentence that refuses it, or nothing.
    static std::string readSection(const char* text, WorldSettings2D& settings, CollisionCategories2D& categories) {
        const core::Json section = core::Json::parse(text);
        const core::JsonReader reader = core::JsonReader::fromSection(section, "haylen.json", "physics2d");
        try {
            settings.readSection(reader);
            categories.readSection(reader);
        } catch (const std::invalid_argument& refusal) {
            return refusal.what();
        }

        return {};
    }

    static void simulate(World2D& world, float seconds) {
        for (int step = 0; step < static_cast<int>(seconds * 60.0F); ++step) {
            world.step(1.0F / 60.0F);
        }
    }

    [[nodiscard]] static std::shared_ptr<const CollisionShape2D> box(math::Vec2 size) {
        return CollisionShape2D::make(CollisionShape2D::Box{size});
    }

    [[nodiscard]] static std::shared_ptr<const CollisionShape2D> circle(float radius) {
        return CollisionShape2D::make(CollisionShape2D::Circle{radius});
    }

    // Builds a column of boxes on a floor and returns them from the bottom up.
    static std::vector<Body2D> stack(World2D& world, int count) {
        (void)world.addBody({.type = Body2D::Type::Static, .shape = box({1000.0F, 40.0F}), .position = {0.0F, 20.0F}});
        const std::shared_ptr<const CollisionShape2D> crate = box({32.0F, 32.0F});
        std::vector<Body2D> boxes;
        for (int index = 0; index < count; ++index) {
            boxes.push_back(world.addBody({.shape = crate, .position = {0.0F, -16.5F - static_cast<float>(index) * 32.5F}}));
        }

        return boxes;
    }
};

TEST_F(WorldTuningTest, StopsFastBodiesAtThinWalls) {
    // Continuous collision stops a fast body at a thin static wall and only a bullet at a thin dynamic wall.
    for (const bool continuous : {true, false}) {
        World2D world({.gravity = {}, .continuous = continuous});
        EXPECT_EQ(world.isContinuousEnabled(), continuous);
        (void)world.addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(CollisionShape2D::Segment{{0.0F, -100.0F}, {0.0F, 100.0F}}), .position = {100.0F, 0.0F}});
        const Body2D ball = world.addBody({.shape = circle(4.0F), .velocity = {20000.0F, 0.0F}});
        world.step(1.0F / 60.0F);
        EXPECT_EQ(ball.getPosition().x < 100.0F, continuous);
    }

    for (const bool bullet : {false, true}) {
        World2D world({.gravity = {}});
        Body2D anchor = world.addBody({.type = Body2D::Type::Static, .position = {300.0F, -200.0F}});
        Body2D plate = world.addBody({.shape = box({4.0F, 200.0F}), .material = {.density = 20.0F}, .position = {300.0F, 0.0F}});
        (void)world.addJoint(Joint2D::Type::Weld, anchor, plate, {.anchorA = {300.0F, -200.0F}});
        const Body2D ball = world.addBody({.shape = circle(4.0F), .velocity = {6000.0F, 0.0F}, .bullet = bullet});
        simulate(world, 0.2F);
        EXPECT_EQ(ball.getPosition().x < 300.0F, bullet);
    }
}

TEST_F(WorldTuningTest, ClampsSpeedsToTheWorldLimit) {
    World2D world({.gravity = {}});
    EXPECT_NEAR(world.getMaxSpeed(), 400.0F * 64.0F, 1.0F);
    Body2D ball = world.addBody({.shape = circle(4.0F), .velocity = {40000.0F, 0.0F}});
    world.step(1.0F / 60.0F);
    EXPECT_NEAR(ball.getVelocity().x, 25600.0F, 1.0F);
    world.setMaxSpeed(60000.0F);
    ball.setVelocity({40000.0F, 0.0F});
    world.step(1.0F / 60.0F);
    EXPECT_NEAR(ball.getVelocity().x, 40000.0F, 1.0F);
    EXPECT_THROW(world.setMaxSpeed(-1.0F), std::invalid_argument);
}

TEST_F(WorldTuningTest, StacksSettleAndSleep) {
    World2D world;
    const std::vector<Body2D> boxes = stack(world, 10);
    simulate(world, 1.0F);
    const math::Vec2 settled = boxes.back().getPosition();
    simulate(world, 3.0F);
    EXPECT_EQ(world.getAwakeBodyCount(), 0U);
    EXPECT_LT(math::Vec2::distance(boxes.back().getPosition(), settled), 1.0F);

    // A sleeping pile reacts to a change of gravity, which wakes every body.
    world.setGravity({0.0F, -980.0F});
    EXPECT_EQ(world.getAwakeBodyCount(), 10U);
    world.step(1.0F / 60.0F);
    EXPECT_LT(boxes.back().getPosition().y, settled.y);

    // Without sleeping the pile stays awake, and more sub-steps cost more and hold more.
    World2D restless({.subSteps = 8, .sleepEnabled = false});
    (void)stack(restless, 5);
    simulate(restless, 4.0F);
    EXPECT_EQ(restless.getAwakeBodyCount(), 5U);
    EXPECT_EQ(restless.getSubSteps(), 8);
    restless.setSubSteps(2);
    EXPECT_EQ(restless.getSubSteps(), 2);
    EXPECT_THROW(restless.setSubSteps(0), std::invalid_argument);
    const World2D::Stats stats = restless.getStats();
    EXPECT_EQ(stats.bodies, 6);
    EXPECT_EQ(stats.awakeBodies, 5);
    EXPECT_GE(stats.contacts, 5);
}

TEST_F(WorldTuningTest, RestitutionAndHitThresholdsDecideSlowImpacts) {
    // A slow ball with full restitution stops dead under the threshold and bounces once the threshold is lowered.
    for (const float threshold : {64.0F, 1.0F}) {
        World2D world({.gravity = {}, .restitutionThreshold = threshold, .hitThreshold = threshold});
        EXPECT_NEAR(world.getRestitutionThreshold(), threshold, 1e-3F);
        (void)world.addBody({.type = Body2D::Type::Static, .shape = box({20.0F, 200.0F}), .position = {100.0F, 0.0F}});
        const Body2D ball = world.addBody({.shape = circle(8.0F), .material = {.restitution = 1.0F}, .velocity = {40.0F, 0.0F}});
        std::size_t hits = 0;
        for (int step = 0; step < 180; ++step) {
            world.step(1.0F / 60.0F);
            hits += world.getContactHits().size();
        }

        EXPECT_EQ(ball.getVelocity().x < -30.0F, threshold < 40.0F);
        EXPECT_EQ(hits > 0, threshold < 40.0F);
    }
}

TEST_F(WorldTuningTest, BodiesReportOnlyTheEventsTheyAskFor) {
    World2D world;
    const Body2D::Events silent{.contact = false, .hit = false};
    (void)world.addBody({.type = Body2D::Type::Static, .shape = box({1000.0F, 20.0F}), .events = silent, .position = {0.0F, 100.0F}});
    Body2D quiet = world.addBody({.shape = box({20.0F, 20.0F}), .events = silent, .position = {-100.0F, 0.0F}});
    (void)world.addBody({.shape = box({20.0F, 20.0F}), .position = {100.0F, 0.0F}});
    EXPECT_EQ(quiet.getEvents(), silent);

    std::size_t begins = 0;
    std::size_t hits = 0;
    for (int step = 0; step < 60; ++step) {
        world.step(1.0F / 60.0F);
        begins += world.getContactBegins().size();
        hits += world.getContactHits().size();
    }

    EXPECT_EQ(begins, 1U);
    EXPECT_EQ(hits, 1U);
    quiet.setEvents({.contact = false});
    EXPECT_TRUE(quiet.getEvents().hit);
    EXPECT_TRUE(quiet.getEvents().sensor);
}

TEST_F(WorldTuningTest, InterpolatesBodiesBetweenSteps) {
    World2D world({.gravity = {}, .interpolate = true});
    EXPECT_TRUE(world.isInterpolating());
    Body2D body = world.addBody({.shape = circle(4.0F), .velocity = {60.0F, 0.0F}});
    world.step(1.0F / 60.0F);
    world.step(1.0F / 60.0F);
    EXPECT_NEAR(world.getInterpolatedTransform(body, 0.0F).position.x, 1.0F, 1e-3F);
    EXPECT_NEAR(world.getInterpolatedTransform(body, 0.5F).position.x, 1.5F, 1e-3F);
    std::vector<float> values(3);
    const std::vector<Body2D> bodies{body};
    world.readTransforms(bodies, values, 0.25F);
    EXPECT_NEAR(values[0], 1.25F, 1e-3F);

    // A teleported body draws where it is, without a blend from where it was.
    body.setTransform({500.0F, 0.0F}, 0.0F);
    EXPECT_NEAR(world.getInterpolatedTransform(body, 0.5F).position.x, 500.0F, 1e-3F);
    World2D plain;
    Body2D other = plain.addBody();
    EXPECT_THROW((void)plain.getInterpolatedTransform(other, 0.5F), std::logic_error);
}

TEST_F(WorldTuningTest, ThreadedStepsMatchSingleThreadedSteps) {
    // Box2D gives the same result on any number of threads, so two runs of a world large enough to use its threads hash alike.
    test::EngineFixture fixture;
    std::vector<std::uint64_t> hashes;
    for (const int threads : {1, 4}) {
        World2D world({.threads = threads}, &fixture.engine().getJobs());
        EXPECT_EQ(world.getThreads(), threads);
        (void)world.addBody({.type = Body2D::Type::Static, .shape = box({3000.0F, 40.0F}), .position = {0.0F, 400.0F}});
        const std::shared_ptr<const CollisionShape2D> crate = box({20.0F, 20.0F});
        std::vector<Body2D> boxes;
        for (int index = 0; index < World2D::kParallelBodies + 200; ++index) {
            boxes.push_back(world.addBody({.shape = crate, .position = {static_cast<float>(index % 40) * 30.0F - 600.0F, 360.0F - static_cast<float>(index / 40) * 22.0F}, .rotation = static_cast<float>(index) * 0.1F}));
        }

        simulate(world, 1.0F);
        hashes.push_back(world.computeStateHash(boxes));
    }

    EXPECT_EQ(hashes[0], hashes[1]);
    EXPECT_THROW(World2D({.threads = 2}), std::invalid_argument);
    EXPECT_THROW(World2D({.threads = 0}), std::invalid_argument);
}

TEST_F(WorldTuningTest, PredictsTheFlightOfABody) {
    // The predicted points match the positions of a body thrown with the same speed, gravity scale and damping.
    World2D world;
    const Body2D thrown = world.addBody({.shape = circle(4.0F), .position = {0.0F, 0.0F}, .velocity = {400.0F, -600.0F}, .linearDamping = 0.2F, .gravityScale = 0.8F});
    const PathPredictor2D::Path path = PathPredictor2D::predict(world, {0.0F, 0.0F}, {400.0F, -600.0F}, {.steps = 60, .gravityScale = 0.8F, .linearDamping = 0.2F, .ignore = {thrown}});
    ASSERT_EQ(path.points.size(), 61U);

    for (std::size_t step = 1; step < path.points.size(); ++step) {
        world.step(1.0F / 60.0F);
        EXPECT_LT(math::Vec2::distance(path.points[step], thrown.getPosition()), 0.5F);
    }

    EXPECT_FALSE(path.hit.has_value());

    // A wall in the way ends the path at the hit.
    (void)world.addBody({.type = Body2D::Type::Static, .shape = box({20.0F, 2000.0F}), .position = {300.0F, 0.0F}});
    const PathPredictor2D::Path blocked = PathPredictor2D::predict(world, {0.0F, 0.0F}, {400.0F, -600.0F}, {.steps = 120, .radius = 4.0F, .ignore = {thrown}});
    ASSERT_TRUE(blocked.hit.has_value());
    EXPECT_NEAR(blocked.points.back().x, 286.0F, 1.0F);
    EXPECT_THROW((void)PathPredictor2D::predict(world, {}, {}, {.steps = 0}), std::invalid_argument);
}

TEST_F(WorldTuningTest, PicksTheNearestBodiesWithinARadius) {
    World2D world({.gravity = {}});
    const Body2D rod = world.addBody({.shape = box({4.0F, 100.0F}), .position = {10.0F, 0.0F}});
    const Body2D coin = world.addBody({.shape = circle(3.0F), .position = {-20.0F, 0.0F}});
    std::vector<Body2D> picked;
    world.pick({0.0F, 0.0F}, 0.0F, picked);
    EXPECT_TRUE(picked.empty());
    world.pick({0.0F, 0.0F}, 25.0F, picked);
    ASSERT_EQ(picked.size(), 2U);
    EXPECT_EQ(picked[0], rod);
    EXPECT_EQ(picked[1], coin);
}

// The `physics2d` section of `haylen.json` sets the defaults of every world and names the categories by their bits, and refuses a key or a value out of its range with a sentence that names the key.
TEST_F(WorldTuningTest, ReadsTheSectionOfHaylenJson) {
    WorldSettings2D settings;
    CollisionCategories2D categories;
    EXPECT_EQ(readSection(R"({"gravity": [0, 500], "subSteps": 8, "maxSpeed": 2000, "sleepEnabled": false, "categories": ["ground", "player"]})", settings, categories), "");
    EXPECT_EQ(settings.gravity, math::Vec2(0.0F, 500.0F));
    EXPECT_EQ(settings.subSteps, 8);
    EXPECT_EQ(settings.maxSpeed, 2000.0F);
    EXPECT_FALSE(settings.sleepEnabled);
    EXPECT_EQ(categories.getBit("player"), 2U);

    EXPECT_EQ(readSection(R"({"subSteps": 0})", settings, categories), "The key \"physics2d.subSteps\" of \"haylen.json\" needs a whole number from 1 to 64, not 0.");
    EXPECT_EQ(readSection(R"({"pixelsPerMeter": -2})", settings, categories), "The key \"physics2d.pixelsPerMeter\" of \"haylen.json\" needs a number above 0, not -2.");
    EXPECT_EQ(readSection(R"({"categories": ["ground", "ground"]})", settings, categories), "The key \"physics2d.categories[1]\" of \"haylen.json\" repeats the category \"ground\", which an earlier item names.");
    EXPECT_NE(readSection(R"({"velocity": 8})", settings, categories).find("unknown key \"velocity\""), std::string::npos);
}

} // namespace haylen::physics2d
