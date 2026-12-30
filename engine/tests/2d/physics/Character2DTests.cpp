#include <gtest/gtest.h>

#include <cmath>
#include <memory>
#include <numbers>
#include <stdexcept>
#include <vector>

#include "2d/physics/box2d/Backend2D.hpp"
#include "haylen/2d/physics/Character2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"

namespace haylen::physics2d {

class Character2DTest : public ::testing::Test {
  protected:
    // Runs the steps an app runs: gravity into the velocity, the move, the velocity clipped against what the character hit, and the world step.
    void walk(Character2D& character, float speed, float seconds) {
        for (int step = 0; step < static_cast<int>(seconds * 60.0F); ++step) {
            velocity = character.clip({speed, velocity.y + 980.0F / 60.0F});
            character.move(velocity / 60.0F);
            velocity = character.clip(velocity);
            world.step(1.0F / 60.0F);
        }
    }

    Body2D floor(math::Vec2 center, math::Vec2 size, float rotation = 0.0F) {
        return world.addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(CollisionShape2D::Box{size}), .position = center, .rotation = rotation});
    }

    std::shared_ptr<box2d::Backend2D> backend = std::make_shared<box2d::Backend2D>();
    PhysicsWorld2D world{{}, backend};
    math::Vec2 velocity{};
    std::shared_ptr<const CollisionShape2D> capsule = CollisionShape2D::make(CollisionShape2D::Capsule{.first = {0.0F, -12.0F}, .second = {0.0F, 12.0F}, .radius = 12.0F});
};

TEST_F(Character2DTest, StandsAndWalksOnTheGround) {
    floor({0.0F, 100.0F}, {2000.0F, 20.0F});
    Character2D character(world, {.shape = capsule});
    walk(character, 0.0F, 1.0F);
    EXPECT_TRUE(character.isOnGround());
    EXPECT_NEAR(character.getPosition().y, 66.0F, 1.0F);
    EXPECT_NEAR(character.getGround().normal.y, -1.0F, 1e-3F);

    walk(character, 300.0F, 1.0F);
    EXPECT_NEAR(character.getPosition().x, 300.0F, 10.0F);
    EXPECT_TRUE(character.isOnGround());
    EXPECT_NEAR(character.getBody().getPosition().x, character.getPosition().x, 6.0F);

    // Once the character stands still its body stops with it instead of drifting on.
    walk(character, 0.0F, 1.0F);
    EXPECT_NEAR(character.getBody().getPosition().x, character.getPosition().x, 0.01F);
    EXPECT_THROW(Character2D(world, {.shape = CollisionShape2D::make(CollisionShape2D::Circle{.radius = 0.5F})}), std::invalid_argument);
    EXPECT_THROW(Character2D(world, {.shape = capsule, .stepHeight = 30.0F}), std::invalid_argument);
}

TEST_F(Character2DTest, SlidesAlongWallsAndClimbsSteps) {
    floor({0.0F, 100.0F}, {2000.0F, 20.0F});
    floor({300.0F, 82.0F}, {200.0F, 16.0F});
    floor({-300.0F, 40.0F}, {40.0F, 100.0F});
    Character2D character(world, {.shape = capsule, .position = {0.0F, 60.0F}, .stepHeight = 20.0F});
    walk(character, 0.0F, 0.5F);

    // A step lower than the step height is climbed, and a wall stops the character.
    walk(character, 300.0F, 0.9F);
    EXPECT_GT(character.getPosition().x, 250.0F);
    EXPECT_NEAR(character.getPosition().y, 50.0F, 1.0F);
    walk(character, -500.0F, 2.5F);
    EXPECT_NEAR(character.getPosition().x, -268.0F, 2.0F);
    EXPECT_TRUE(character.isOnWall());
    EXPECT_TRUE(character.isOnGround());
}

TEST_F(Character2DTest, StandsOnSlopesUnderItsLimit) {
    // Idle on a 30 degree ramp the character stays put, and on a 60 degree ramp it slides down.
    const float gentle = std::numbers::pi_v<float> / 6.0F;
    const float steep = std::numbers::pi_v<float> / 3.0F;
    floor({0.0F, 0.0F}, {600.0F, 20.0F}, gentle);
    floor({2000.0F, 0.0F}, {600.0F, 20.0F}, steep);
    Character2D standing(world, {.shape = capsule, .position = {0.0F, -60.0F}});
    Character2D sliding(world, {.shape = capsule, .position = {2000.0F, -80.0F}});
    walk(standing, 0.0F, 0.5F);
    const math::Vec2 rest = standing.getPosition();
    walk(standing, 0.0F, 2.0F);
    EXPECT_TRUE(standing.isOnGround());
    EXPECT_LT(math::Vec2::distance(standing.getPosition(), rest), 1.0F);

    velocity = {};
    const math::Vec2 start = sliding.getPosition();
    walk(sliding, 0.0F, 1.0F);
    EXPECT_GT(sliding.getPosition().y, start.y + 50.0F);
    EXPECT_FALSE(sliding.isOnGround());
}

TEST_F(Character2DTest, SnapsToTheGroundOverCrests) {
    // Running over a crest and down a 30 degree slope keeps the character on the ground at every step.
    const float slope = std::numbers::pi_v<float> / 6.0F;
    static_cast<void>(world.addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(CollisionShape2D::Chain{.points = {{-600.0F, 0.0F}, {0.0F, 0.0F}, {600.0F * std::cos(slope), 600.0F * std::sin(slope)}}})}));
    Character2D character(world, {.shape = capsule, .position = {-300.0F, -24.0F}, .floorDistance = 12.0F});
    walk(character, 0.0F, 0.3F);
    int airborne = 0;
    for (int step = 0; step < 90; ++step) {
        walk(character, 400.0F, 1.0F / 60.0F);
        airborne += character.isOnGround() ? 0 : 1;
    }

    EXPECT_EQ(airborne, 0);
    EXPECT_GT(character.getPosition().x, 200.0F);
}

TEST_F(Character2DTest, KeepsItsBodyWhenTheGameStopsMovingIt) {
    // A game that stops calling "move", as in a pause or a cutscene, leaves the body where the character stands.
    Character2D character(world, {.shape = capsule});
    character.move({5.0F, 0.0F});
    for (int step = 0; step < 60; ++step) {
        world.step(1.0F / 60.0F);
    }

    EXPECT_NEAR(character.getBody().getPosition().x, 5.0F, 0.01F);

    // A respawn right after a move takes the body along and leaves none of the velocity of the move.
    character.move({5.0F, 0.0F});
    character.setPosition({1000.0F, 0.0F});
    world.step(1.0F / 60.0F);
    EXPECT_NEAR(character.getBody().getPosition().x, 1000.0F, 0.01F);
}

TEST_F(Character2DTest, TellsTheWallAtItsSideWhileItRises) {
    floor({30.0F, 0.0F}, {20.0F, 1000.0F});
    Character2D character(world, {.shape = capsule});
    character.move({20.0F, 1.0F});
    EXPECT_TRUE(character.isOnWall());

    character.move({-50.0F, -2.0F});
    EXPECT_FALSE(character.isOnWall());
    character.move({80.0F, -2.0F});
    EXPECT_TRUE(character.isOnWall());
}

TEST_F(Character2DTest, StandsOnTheEdgeOfAPlatformWithAPartOfItsFeet) {
    // The top of the platform lies at 90 and its edge at 100, so the round bottom of a character whose middle stands 6 units past the edge rests on the corner.
    floor({0.0F, 100.0F}, {200.0F, 20.0F});
    Character2D character(world, {.shape = capsule, .position = {106.0F, 60.0F}, .stepHeight = 16.0F});
    const float resting = 90.0F - 12.0F - std::sqrt(12.0F * 12.0F - 6.0F * 6.0F);
    walk(character, 0.0F, 0.5F);
    for (int step = 0; step < 60; ++step) {
        walk(character, 0.0F, 1.0F / 60.0F);
        ASSERT_TRUE(character.isOnGround()) << "Step " << step;
        ASSERT_NEAR(character.getPosition().y, resting, 1.0F) << "Step " << step;
    }

    EXPECT_NEAR(character.getPosition().x, 106.0F, 0.1F);
    velocity = {0.0F, -400.0F};
    walk(character, 0.0F, 0.2F);
    EXPECT_LT(character.getPosition().y, resting - 30.0F);
    walk(character, 0.0F, 1.5F);
    EXPECT_TRUE(character.isOnGround());

    // The corner is too steep to stand on once most of the feet hang over the edge.
    character.setPosition({111.0F, 60.0F});
    velocity = {};
    walk(character, 0.0F, 1.0F);
    EXPECT_FALSE(character.isOnGround());
    EXPECT_GT(character.getPosition().y, 200.0F);
}

TEST_F(Character2DTest, WalksOverGapsThinnerThanItsFeet) {
    for (int plank = -4; plank < 5; ++plank) {
        floor({static_cast<float>(plank) * 70.0F, 100.0F}, {60.0F, 20.0F});
    }

    Character2D character(world, {.shape = capsule, .position = {-250.0F, 60.0F}, .stepHeight = 16.0F});
    walk(character, 0.0F, 0.5F);
    int airborne = 0;
    while (character.getPosition().x < 250.0F && airborne == 0) {
        walk(character, 60.0F, 1.0F / 60.0F);
        airborne += character.isOnGround() ? 0 : 1;
    }

    EXPECT_EQ(airborne, 0) << "At " << character.getPosition().x;
}

TEST_F(Character2DTest, RidesMovingPlatforms) {
    // A character that stands on a kinematic platform ends every step at the same place on it, in every direction of the platform.
    for (const math::Vec2 speed : {math::Vec2{0.0F, -300.0F}, math::Vec2{0.0F, 300.0F}, math::Vec2{300.0F, 0.0F}, math::Vec2{-200.0F, -100.0F}}) {
        Body2D platform = world.addBody({.type = Body2D::Type::Kinematic, .shape = CollisionShape2D::make(CollisionShape2D::Box{{300.0F, 20.0F}}), .position = {0.0F, 100.0F}});
        Character2D character(world, {.shape = capsule, .position = {0.0F, 60.0F}});
        velocity = {};
        walk(character, 0.0F, 0.2F);
        const math::Vec2 place = character.getPosition() - platform.getPosition();
        platform.setLinearVelocity(speed);
        for (int step = 0; step < 60; ++step) {
            walk(character, 0.0F, 1.0F / 60.0F);
            ASSERT_TRUE(character.isOnGround()) << "Step " << step;
            ASSERT_LT(math::Vec2::distance(character.getPosition() - platform.getPosition(), place), 0.1F) << "Step " << step << " at " << speed.x << ", " << speed.y;
        }

        ASSERT_TRUE(character.getGround().body.has_value());
        EXPECT_NEAR(character.getGround().velocity.x, speed.x, 1.0F);

        // A wall stops the character and lets the platform go on under it.
        const float side = std::copysign(1.0F, speed.x);
        Body2D wall = floor(character.getPosition() + math::Vec2{side * 40.0F, -300.0F}, {20.0F, 700.0F});
        walk(character, 0.0F, 0.3F);
        EXPECT_LT((character.getPosition().x - wall.getPosition().x) * side, -21.0F);
        EXPECT_NEAR(character.getPosition().y - platform.getPosition().y, place.y, 0.1F);
        character.remove();
        platform.remove();
        wall.remove();
    }
}

TEST_F(Character2DTest, PushesCratesAndStopsAtCeilings) {
    floor({0.0F, 100.0F}, {2000.0F, 20.0F});
    const Body2D crate = world.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Box{{32.0F, 32.0F}}), .material = {.friction = 0.3F}, .position = {80.0F, 74.0F}});
    Character2D character(world, {.shape = capsule, .position = {0.0F, 60.0F}});
    walk(character, 200.0F, 1.5F);
    EXPECT_GT(crate.getPosition().x, 200.0F);

    // A jump under a low ceiling stops there and the character falls back.
    floor({-400.0F, 0.0F}, {200.0F, 20.0F});
    character.setPosition({-400.0F, 60.0F});
    velocity = {0.0F, -600.0F};
    bool bumped = false;
    for (int step = 0; step < 30; ++step) {
        character.move(velocity / 60.0F);
        bumped = bumped || character.isOnCeiling();
        velocity = character.clip(velocity + math::Vec2{0.0F, 980.0F / 60.0F});
        world.step(1.0F / 60.0F);
    }

    EXPECT_TRUE(bumped);
    EXPECT_GT(character.getPosition().y, 30.0F);
}

TEST_F(Character2DTest, JumpsUpThroughOneWayPlatformsAndDropsDown) {
    // A character jumps up through a one-way platform from below, lands on it and drops through it back to the floor.
    floor({0.0F, 100.0F}, {2000.0F, 20.0F});
    const Body2D ledge = world.addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(CollisionShape2D::Box{{200.0F, 10.0F}}), .material = {.oneWay = math::Vec2{0.0F, -1.0F}}, .position = {0.0F, 20.0F}});
    Character2D character(world, {.shape = capsule, .position = {0.0F, 66.0F}});
    walk(character, 0.0F, 0.2F);
    ASSERT_TRUE(character.isOnGround());
    velocity = {0.0F, -700.0F};
    for (int step = 0; step < 90; ++step) {
        character.move(velocity / 60.0F);
        velocity = character.clip(velocity + math::Vec2{0.0F, 980.0F / 60.0F});
        world.step(1.0F / 60.0F);
    }

    EXPECT_TRUE(character.isOnGround());
    EXPECT_NEAR(character.getPosition().y, -9.0F, 1.0F);
    ASSERT_TRUE(character.getGround().body.has_value());
    EXPECT_EQ(*character.getGround().body, ledge);

    character.dropThrough(0.2F);
    walk(character, 0.0F, 1.0F);
    EXPECT_NEAR(character.getPosition().y, 66.0F, 1.0F);
    EXPECT_THROW(character.dropThrough(-1.0F), std::invalid_argument);
}

TEST_F(Character2DTest, CrouchesUnderACeilingAndComesBackToItAcrossTheRollback) {
    // The shapes stand above their origin, so the feet stay in place, and the passage leaves 40 units over a floor whose top lies at 0.
    const auto upright = CollisionShape2D::make(CollisionShape2D::Capsule{.first = {0.0F, -52.0F}, .second = {0.0F, -12.0F}, .radius = 12.0F});
    const auto crouched = CollisionShape2D::make(CollisionShape2D::Capsule{.first = {0.0F, -20.0F}, .second = {0.0F, -12.0F}, .radius = 12.0F});
    floor({0.0F, 10.0F}, {2000.0F, 20.0F});
    floor({150.0F, -70.0F}, {100.0F, 60.0F});
    Character2D character(world, {.shape = upright, .position = {0.0F, -1.0F}});
    const Body2D body = character.getBody();
    walk(character, 0.0F, 0.3F);
    const math::Vec2 feet = character.getPosition();
    ASSERT_TRUE(character.switchShape(crouched));
    EXPECT_EQ(character.getPosition(), feet);
    EXPECT_TRUE(character.isOnGround());

    walk(character, 300.0F, 0.5F);
    EXPECT_NEAR(character.getPosition().x, 150.0F, 8.0F);
    EXPECT_FALSE(character.switchShape(upright));
    PhysicsWorld2D::State low;
    world.save(low);
    const std::uint64_t saved = world.computeStateHash();

    walk(character, 300.0F, 0.5F);
    ASSERT_TRUE(character.switchShape(upright));
    walk(character, 0.0F, 0.2F);
    EXPECT_TRUE(character.isOnGround());
    EXPECT_NEAR(character.getPosition().y, feet.y, 0.5F);

    // The state of the crouch comes back with the low shape, so the ceiling still stops it from standing up.
    const std::uint64_t later = world.computeStateHash();
    world.restore(low);
    EXPECT_EQ(world.computeStateHash(), saved);
    EXPECT_EQ(character.getBody(), body);
    EXPECT_FALSE(character.switchShape(upright));
    walk(character, 300.0F, 0.5F);
    ASSERT_TRUE(character.switchShape(upright));
    walk(character, 0.0F, 0.2F);
    EXPECT_EQ(world.computeStateHash(), later);
    EXPECT_THROW(static_cast<void>(character.switchShape(CollisionShape2D::make(CollisionShape2D::Box{{20.0F, 20.0F}}))), std::invalid_argument);
}

} // namespace haylen::physics2d
