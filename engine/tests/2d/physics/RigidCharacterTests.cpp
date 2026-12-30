#include <gtest/gtest.h>

#include <memory>
#include <stdexcept>

#include "2d/physics/box2d/Backend2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/2d/physics/RigidCharacter2D.hpp"

namespace haylen::physics2d {

class RigidCharacter2DTest : public ::testing::Test {
  protected:
    Body2D box(math::Vec2 position, math::Vec2 size, Body2D::Type type = Body2D::Type::Static, float rotation = 0.0F) {
        return world.addBody({.type = type, .shape = CollisionShape2D::make(CollisionShape2D::Box{size}), .position = position, .rotation = rotation});
    }

    void run(int steps) {
        for (int step = 0; step < steps; ++step) {
            world.step(1.0F / 60.0F);
        }
    }

    // A capsule whose feet are at the position of its body.
    [[nodiscard]] static std::shared_ptr<const CollisionShape2D> capsule(float height) {
        return CollisionShape2D::make(CollisionShape2D::Capsule{.first = {0.0F, 12.0F - height}, .second = {0.0F, -12.0F}, .radius = 12.0F});
    }

    std::shared_ptr<box2d::Backend2D> backend = std::make_shared<box2d::Backend2D>();
    PhysicsWorld2D world{{}, backend};
};

TEST_F(RigidCharacter2DTest, TellsTheGroundItCanStandOnFromTheOneTooSteep) {
    Body2D lift = box({0.0F, 110.0F}, {400.0F, 20.0F}, Body2D::Type::Kinematic);
    static_cast<void>(box({1000.0F, 100.0F}, {400.0F, 20.0F}, Body2D::Type::Static, 1.1F));
    RigidCharacter2D hero(world, {.shape = capsule(56.0F), .position = {0.0F, 95.0F}});
    RigidCharacter2D climber(world, {.shape = capsule(56.0F), .position = {1000.0F, 60.0F}, .friction = 0.0F});
    EXPECT_FALSE(hero.isOnGround());

    lift.setLinearVelocity({0.0F, -60.0F});
    run(20);
    const CharacterGround2D ground = hero.getGround();
    EXPECT_EQ(ground.state, CharacterGround2D::State::OnGround);
    EXPECT_EQ(ground.body, lift);
    EXPECT_NEAR(ground.normal.y, -1.0F, 1e-3F);
    EXPECT_NEAR(ground.velocity.y, -60.0F, 1e-3F);
    EXPECT_NEAR(hero.getPosition().y, ground.position.y, 1.0F);
    EXPECT_EQ(climber.getGround().state, CharacterGround2D::State::OnSteepGround);

    // A jump leaves the ground, and what the hero stood on goes with a removed character.
    hero.setVelocity({0.0F, -600.0F});
    run(10);
    EXPECT_EQ(hero.getGround().state, CharacterGround2D::State::InAir);
    hero.remove();
    EXPECT_FALSE(hero.isValid());
    EXPECT_THROW(hero.setVelocity({}), std::logic_error);
}

TEST_F(RigidCharacter2DTest, StaysCrouchedUnderALowCeilingAndUprightWhenACrateHitsIt) {
    static_cast<void>(box({0.0F, 110.0F}, {2000.0F, 20.0F}));
    static_cast<void>(box({0.0F, 50.0F}, {200.0F, 20.0F}));
    RigidCharacter2D hero(world, {.shape = capsule(28.0F), .position = {0.0F, 100.0F}});
    run(30);
    EXPECT_FALSE(hero.switchShape(capsule(56.0F)));
    hero.setPosition({400.0F, 99.0F});
    run(30);
    ASSERT_TRUE(hero.switchShape(capsule(56.0F)));
    EXPECT_NEAR(hero.getBody().getMass(), 70.0F, 1e-2F);

    // The solver throws the character aside, which never turns over.
    Body2D crate = box({300.0F, 70.0F}, {40.0F, 40.0F}, Body2D::Type::Dynamic);
    crate.setMass(200.0F);
    crate.setLinearVelocity({900.0F, 0.0F});
    run(30);
    EXPECT_GT(hero.getPosition().x, 430.0F);
    EXPECT_EQ(hero.getBody().getRotation(), 0.0F);
}

} // namespace haylen::physics2d
