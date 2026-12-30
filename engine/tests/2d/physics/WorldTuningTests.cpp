#include <gtest/gtest.h>

#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "2d/physics/box2d/Backend2D.hpp"
#include "haylen/2d/physics/CollisionCategories2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/PathPredictor2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/2d/physics/WorldSettings2D.hpp"
#include "haylen/2d/physics/WorldStats2D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"

namespace haylen::physics2d {

class WorldTuning2DTest : public ::testing::Test {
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

    static void simulate(PhysicsWorld2D& world, float seconds) {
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
    static std::vector<Body2D> stack(PhysicsWorld2D& world, int count) {
        static_cast<void>(world.addBody({.type = Body2D::Type::Static, .shape = box({1000.0F, 40.0F}), .position = {0.0F, 20.0F}}));
        const std::shared_ptr<const CollisionShape2D> crate = box({32.0F, 32.0F});
        std::vector<Body2D> boxes;
        for (int index = 0; index < count; ++index) {
            boxes.push_back(world.addBody({.shape = crate, .position = {0.0F, -16.5F - static_cast<float>(index) * 32.5F}}));
        }

        return boxes;
    }

    std::shared_ptr<box2d::Backend2D> backend = std::make_shared<box2d::Backend2D>();
};

TEST_F(WorldTuning2DTest, StopsFastBodiesAtThinWalls) {
    // Continuous collision stops a fast body at a thin static wall and only a bullet at a thin dynamic wall.
    for (const bool continuous : {true, false}) {
        PhysicsWorld2D world({.gravity = {}, .continuous = continuous}, backend);
        EXPECT_EQ(world.isContinuousEnabled(), continuous);
        static_cast<void>(world.addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(CollisionShape2D::Segment{{0.0F, -100.0F}, {0.0F, 100.0F}}), .position = {100.0F, 0.0F}}));
        const Body2D ball = world.addBody({.shape = circle(4.0F), .linearVelocity = {20000.0F, 0.0F}});
        world.step(1.0F / 60.0F);
        EXPECT_EQ(ball.getPosition().x < 100.0F, continuous);
    }

    for (const bool bullet : {false, true}) {
        PhysicsWorld2D world({.gravity = {}}, backend);
        Body2D anchor = world.addBody({.type = Body2D::Type::Static, .position = {300.0F, -200.0F}});
        Body2D plate = world.addBody({.shape = box({4.0F, 200.0F}), .material = {.density = 20.0F}, .position = {300.0F, 0.0F}});
        static_cast<void>(world.addJoint(Joint2D::Type::Fixed, anchor, plate, {.point = {300.0F, -200.0F}}));
        const Body2D ball = world.addBody({.shape = circle(4.0F), .linearVelocity = {6000.0F, 0.0F}, .bullet = bullet});
        simulate(world, 0.2F);
        EXPECT_EQ(ball.getPosition().x < 300.0F, bullet);
    }
}

TEST_F(WorldTuning2DTest, ClampsSpeedsToTheWorldLimit) {
    PhysicsWorld2D world({.gravity = {}}, backend);
    EXPECT_NEAR(world.getMaxLinearSpeed(), 400.0F * 64.0F, 1.0F);
    Body2D ball = world.addBody({.shape = circle(4.0F), .linearVelocity = {40000.0F, 0.0F}});
    world.step(1.0F / 60.0F);
    EXPECT_NEAR(ball.getLinearVelocity().x, 25600.0F, 1.0F);
    world.setMaxLinearSpeed(60000.0F);
    ball.setLinearVelocity({40000.0F, 0.0F});
    world.step(1.0F / 60.0F);
    EXPECT_NEAR(ball.getLinearVelocity().x, 40000.0F, 1.0F);
    EXPECT_THROW(world.setMaxLinearSpeed(-1.0F), std::invalid_argument);
}

TEST_F(WorldTuning2DTest, StacksSettleAndSleep) {
    PhysicsWorld2D world{{}, backend};
    const std::vector<Body2D> boxes = stack(world, 10);
    simulate(world, 1.0F);
    const math::Vec2 settled = boxes.back().getPosition();
    simulate(world, 3.0F);
    EXPECT_EQ(world.getActiveBodyCount(), 0U);
    EXPECT_LT(math::Vec2::distance(boxes.back().getPosition(), settled), 1.0F);

    // A sleeping pile reacts to a change of gravity, which wakes every body.
    world.setGravity({0.0F, -980.0F});
    EXPECT_EQ(world.getActiveBodyCount(), 10U);
    world.step(1.0F / 60.0F);
    EXPECT_LT(boxes.back().getPosition().y, settled.y);

    // Without sleeping the pile stays awake, and more sub-steps cost more and hold more.
    PhysicsWorld2D restless({.subSteps = 8, .sleepEnabled = false}, backend);
    static_cast<void>(stack(restless, 5));
    simulate(restless, 4.0F);
    EXPECT_EQ(restless.getActiveBodyCount(), 5U);
    EXPECT_EQ(restless.getSubSteps(), 8);
    restless.setSubSteps(2);
    EXPECT_EQ(restless.getSubSteps(), 2);
    EXPECT_THROW(restless.setSubSteps(0), std::invalid_argument);
    const WorldStats2D stats = restless.getStats();
    EXPECT_EQ(stats.bodies, 6);
    EXPECT_EQ(stats.activeBodies, 5);
    EXPECT_GE(stats.contacts, 5);
}

TEST_F(WorldTuning2DTest, RestitutionAndHitThresholdsDecideSlowImpacts) {
    // A slow ball with full restitution stops dead under the threshold and bounces once the threshold is lowered.
    for (const float threshold : {64.0F, 1.0F}) {
        PhysicsWorld2D world({.gravity = {}, .restitutionThreshold = threshold, .hitThreshold = threshold}, backend);
        EXPECT_NEAR(world.getRestitutionThreshold(), threshold, 1e-3F);
        static_cast<void>(world.addBody({.type = Body2D::Type::Static, .shape = box({20.0F, 200.0F}), .position = {100.0F, 0.0F}}));
        const Body2D ball = world.addBody({.shape = circle(8.0F), .material = {.restitution = 1.0F}, .linearVelocity = {40.0F, 0.0F}});
        std::size_t hits = 0;
        for (int step = 0; step < 180; ++step) {
            world.step(1.0F / 60.0F);
            hits += world.getContactHits().size();
        }

        EXPECT_EQ(ball.getLinearVelocity().x < -30.0F, threshold < 40.0F);
        EXPECT_EQ(hits > 0, threshold < 40.0F);
    }
}

TEST_F(WorldTuning2DTest, BodiesReportOnlyTheEventsTheyAskFor) {
    PhysicsWorld2D world{{}, backend};
    const Body2D::Events silent{.contact = false, .hit = false};
    static_cast<void>(world.addBody({.type = Body2D::Type::Static, .shape = box({1000.0F, 20.0F}), .events = silent, .position = {0.0F, 100.0F}}));
    Body2D quiet = world.addBody({.shape = box({20.0F, 20.0F}), .events = silent, .position = {-100.0F, 0.0F}});
    static_cast<void>(world.addBody({.shape = box({20.0F, 20.0F}), .position = {100.0F, 0.0F}}));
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

TEST_F(WorldTuning2DTest, InterpolatesBodiesBetweenSteps) {
    PhysicsWorld2D world({.gravity = {}, .interpolate = true}, backend);
    EXPECT_TRUE(world.isInterpolating());
    Body2D body = world.addBody({.shape = circle(4.0F), .linearVelocity = {60.0F, 0.0F}});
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

    // The step after the teleport starts from the new place, so the blend never crosses the way between the two.
    world.step(1.0F / 60.0F);
    EXPECT_NEAR(world.getInterpolatedTransform(body, 0.0F).position.x, 500.0F, 1e-3F);
    EXPECT_NEAR(world.getInterpolatedTransform(body, 0.5F).position.x, 500.5F, 1e-3F);
    PhysicsWorld2D plain{{}, backend};
    Body2D other = plain.addBody();
    EXPECT_THROW(static_cast<void>(plain.getInterpolatedTransform(other, 0.5F)), std::logic_error);
}

TEST_F(WorldTuning2DTest, DrawsABodyFromTheFirstStepThatMovesIt) {
    // A body moves by one unit in each step and three frames show each step, so every frame draws it a third of a unit farther, from the place where the body was added, slept or came back to with a saved state.
    PhysicsWorld2D world({.gravity = {}, .interpolate = true}, backend);
    Body2D body = world.addBody({.shape = circle(4.0F), .position = {100.0F, 0.0F}, .linearVelocity = {60.0F, 0.0F}});
    PhysicsWorld2D::State thrown;
    world.save(thrown);
    // clang-format off
    const auto expectEvenFrames = [&](float start) {
        for (int frame = 0; frame < 9; ++frame) {
            if (frame % 3 == 0) {
                world.step(1.0F / 60.0F);
            }

            const float drawn = world.getInterpolatedTransform(body, static_cast<float>(frame % 3) / 3.0F).position.x;
            EXPECT_NEAR(drawn, start + static_cast<float>(frame) / 3.0F, 1e-2F) << "Frame " << frame;
        }
    };
    // clang-format on
    expectEvenFrames(100.0F);

    body.setLinearVelocity({});
    for (int step = 0; step < 120; ++step) {
        world.step(1.0F / 60.0F);
    }

    ASSERT_FALSE(body.isAwake());
    const float rest = body.getPosition().x;
    body.setLinearVelocity({60.0F, 0.0F});
    expectEvenFrames(rest);

    world.restore(thrown);
    expectEvenFrames(100.0F);
}

TEST_F(WorldTuning2DTest, PredictsTheFlightOfABody) {
    // The predicted points match the positions of a body thrown with the same speed, gravity scale and damping.
    PhysicsWorld2D world{{}, backend};
    const Body2D thrown = world.addBody({.shape = circle(4.0F), .position = {0.0F, 0.0F}, .linearVelocity = {400.0F, -600.0F}, .linearDamping = 0.2F, .gravityScale = 0.8F});
    const PathPredictor2D::Path path = PathPredictor2D::predict(world, {0.0F, 0.0F}, {400.0F, -600.0F}, {.steps = 60, .gravityScale = 0.8F, .linearDamping = 0.2F, .ignore = {thrown}});
    ASSERT_EQ(path.points.size(), 61U);

    for (std::size_t step = 1; step < path.points.size(); ++step) {
        world.step(1.0F / 60.0F);
        EXPECT_LT(math::Vec2::distance(path.points[step], thrown.getPosition()), 0.5F);
    }

    EXPECT_FALSE(path.hit.has_value());

    // A wall in the way ends the path at the hit.
    static_cast<void>(world.addBody({.type = Body2D::Type::Static, .shape = box({20.0F, 2000.0F}), .position = {300.0F, 0.0F}}));
    const PathPredictor2D::Path blocked = PathPredictor2D::predict(world, {0.0F, 0.0F}, {400.0F, -600.0F}, {.steps = 120, .radius = 4.0F, .ignore = {thrown}});
    ASSERT_TRUE(blocked.hit.has_value());
    EXPECT_NEAR(blocked.points.back().x, 286.0F, 1.0F);
    EXPECT_THROW(static_cast<void>(PathPredictor2D::predict(world, {}, {}, {.steps = 0})), std::invalid_argument);
}

// The `physics2d` section of `haylen.json` sets the defaults of every world and names the categories by their bits, and refuses a key or a value out of its range with a sentence that names the key.
TEST_F(WorldTuning2DTest, ReadsTheSectionOfHaylenJson) {
    WorldSettings2D settings;
    CollisionCategories2D categories;
    EXPECT_EQ(readSection(R"({"gravity": [0, 500], "subSteps": 8, "maxLinearSpeed": 2000, "sleepEnabled": false, "categories": ["ground", "player"]})", settings, categories), "");
    EXPECT_EQ(settings.gravity, math::Vec2(0.0F, 500.0F));
    EXPECT_EQ(settings.subSteps, 8);
    EXPECT_EQ(settings.maxLinearSpeed, 2000.0F);
    EXPECT_FALSE(settings.sleepEnabled);
    EXPECT_EQ(categories.getBit("player"), 2U);

    EXPECT_EQ(readSection(R"({"subSteps": 0})", settings, categories), "The key \"physics2d.subSteps\" of \"haylen.json\" needs a whole number from 1 to 64, not 0.");
    EXPECT_EQ(readSection(R"({"pixelsPerMeter": -2})", settings, categories), "The key \"physics2d.pixelsPerMeter\" of \"haylen.json\" needs a number above 0, not -2.");
    EXPECT_EQ(readSection(R"({"categories": ["ground", "ground"]})", settings, categories), "The key \"physics2d.categories[1]\" of \"haylen.json\" repeats the category \"ground\", which an earlier item names.");
    EXPECT_NE(readSection(R"({"velocity": 8})", settings, categories).find("unknown key \"velocity\""), std::string::npos);
}

} // namespace haylen::physics2d
