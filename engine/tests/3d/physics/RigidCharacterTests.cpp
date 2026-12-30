#include <gtest/gtest.h>

#include <memory>
#include <stdexcept>
#include <string>

#include "3d/physics/jolt/Backend3D.hpp"
#include "haylen/3d/physics/Character3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/physics/RigidCharacter3D.hpp"

namespace haylen::physics3d {

class PhysicsRigidCharacter3DTest : public ::testing::Test {
  protected:
    static constexpr float kStep = 1.0F / 60.0F;

    [[nodiscard]] std::shared_ptr<const CollisionShape3D> make(CollisionShape3D::Geometry geometry) const {
        return backend->createShape({.geometry = std::move(geometry)});
    }

    // A capsule of the height whose feet lie at the origin of the character.
    [[nodiscard]] std::shared_ptr<const CollisionShape3D> standing(float height) const {
        return make(CollisionShape3D::StaticCompound{.children = {{.shape = make(CollisionShape3D::Capsule{.height = height, .radius = 0.3F}), .position = {0.0F, height * 0.5F, 0.0F}}}});
    }

    // A floor whose top lies at zero, a hundred meters wide.
    Body3D addFloor(PhysicsWorld3D& world) const {
        return world.addBody({.type = Body3D::Type::Static, .shape = make(CollisionShape3D::Box{.size = {100.0F, 1.0F, 100.0F}}), .position = {0.0F, -0.5F, 0.0F}});
    }

    static void run(PhysicsWorld3D& world, int steps) {
        for (int step = 0; step < steps; ++step) {
            world.step(kStep);
        }
    }

    // Walks the rigid character along x at the speed for the steps, keeping the velocity that gravity gives it along y, as the input of a player does.
    static void walk(PhysicsWorld3D& world, RigidCharacter3D& character, float speed, int steps) {
        for (int step = 0; step < steps; ++step) {
            character.setVelocity({speed, character.getVelocity().y, 0.0F});
            world.step(kStep);
        }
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

TEST_F(PhysicsRigidCharacter3DTest, FallsOntoTheFloorStandsOnItAndWalks) {
    PhysicsWorld3D world({}, backend);
    const Body3D floor = addFloor(world);
    RigidCharacter3D hero(world, {.shape = standing(1.8F), .position = {0.0F, 2.0F, 0.0F}});
    EXPECT_FALSE(hero.isOnGround());
    EXPECT_EQ(hero.getBody().getType(), Body3D::Type::Dynamic);
    EXPECT_EQ(world.getStats().bodies, 2);

    run(world, 90);
    EXPECT_TRUE(hero.isOnGround());
    EXPECT_NEAR(hero.getTransform().position.y, 0.0F, 0.05F);
    ASSERT_TRUE(hero.getGround().body);
    EXPECT_EQ(*hero.getGround().body, floor);

    walk(world, hero, 2.0F, 60);
    EXPECT_NEAR(hero.getTransform().position.x, 2.0F, 0.1F);
    EXPECT_TRUE(hero.isOnGround());
}

TEST_F(PhysicsRigidCharacter3DTest, RefusesAShapeThatDoesNotFitUnderALowCeiling) {
    PhysicsWorld3D world({}, backend);
    addFloor(world);
    world.addBody({.type = Body3D::Type::Static, .shape = make(CollisionShape3D::Box{.size = {4.0F, 0.2F, 4.0F}}), .position = {0.0F, 1.3F, 0.0F}});
    RigidCharacter3D hero(world, {.shape = standing(1.0F)});
    run(world, 10);

    EXPECT_FALSE(hero.switchShape(standing(1.8F)));
    hero.setTransform({.position = {6.0F, 0.0F, 0.0F}});
    EXPECT_TRUE(hero.switchShape(standing(1.8F)));
    EXPECT_EQ(hero.getBody().getShape(), hero.getOptions().shape);
}

TEST_F(PhysicsRigidCharacter3DTest, RefusesOptionsWithSentencesThatNameThemAndKeepsItsBody) {
    PhysicsWorld3D world({}, backend);
    EXPECT_EQ(refusal<std::invalid_argument>([&] { static_cast<void>(RigidCharacter3D(world, {})); }), "A 3D character needs a shape, such as a capsule.");
    EXPECT_EQ(refusal<std::invalid_argument>([&] { static_cast<void>(RigidCharacter3D(world, {.shape = standing(1.8F), .up = {0.0F, 2.0F, 0.0F}})); }), "The \"up\" direction of a 3D character must be a vector of length one.");
    EXPECT_EQ(refusal<std::invalid_argument>([&] { static_cast<void>(RigidCharacter3D(world, {.shape = standing(1.8F), .mass = 0.0F})); }), "The mass of a 3D rigid character must be a number from 1e-9 to 1e15 kilograms, and its friction and gravity scale finite numbers of zero or more.");

    auto hero = std::make_unique<RigidCharacter3D>(world, RigidCharacter3D::Options{.shape = standing(1.8F)});
    RigidCharacter3D::Options heavier = hero->getOptions();
    heavier.mass = 90.0F;
    EXPECT_EQ(refusal<std::invalid_argument>([&] { hero->setOptions(heavier); }), "The mass, friction, gravity scale, category and mask of a 3D rigid character are those of its body. Change them through the body.");

    Body3D body = hero->getBody();
    EXPECT_EQ(refusal<std::logic_error>([&] { body.remove(); }), "The body of a 3D character belongs to the character. Change it through the character.");
    hero.reset();
    run(world, 2);
    EXPECT_FALSE(body.isValid());
    EXPECT_EQ(world.getStats().bodies, 0);
}

// A virtual character pushes a rigid one as it pushes any body, and a rigid character meets a virtual one through the body of the virtual one. A virtual character made without a body never stops a rigid one, which only pushes it out of its way as the virtual one moves out of the bodies it overlaps.
TEST_F(PhysicsRigidCharacter3DTest, MeetsVirtualCharactersBothWays) {
    PhysicsWorld3D world({}, backend);
    addFloor(world);
    RigidCharacter3D pushed(world, {.shape = standing(1.8F), .position = {2.0F, 0.0F, 0.0F}});
    Character3D pusher(world, {.shape = standing(1.8F), .position = {0.0F, 0.0F, 0.0F}, .strength = 400.0F});
    run(world, 10);
    pusher.setVelocity({1.5F, 0.0F, 0.0F});
    run(world, 120);
    EXPECT_GT(pushed.getTransform().position.x, 3.0F);

    RigidCharacter3D walker(world, {.shape = standing(1.8F), .position = {0.0F, 0.0F, 8.0F}});
    Character3D guard(world, {.shape = standing(1.8F), .position = {2.0F, 0.0F, 8.0F}});
    RigidCharacter3D other(world, {.shape = standing(1.8F), .position = {0.0F, 0.0F, 16.0F}});
    Character3D ghost(world, {.shape = standing(1.8F), .position = {2.0F, 0.0F, 16.0F}, .innerBody = false});
    run(world, 10);
    for (int step = 0; step < 120; ++step) {
        walker.setVelocity({1.5F, walker.getVelocity().y, 0.0F});
        other.setVelocity({1.5F, other.getVelocity().y, 0.0F});
        world.step(kStep);
    }

    EXPECT_LT(walker.getTransform().position.x, guard.getTransform().position.x - 0.5F);
    EXPECT_NEAR(other.getTransform().position.x, 1.5F * 120.0F * kStep, 0.1F);
    EXPECT_GT(ghost.getTransform().position.x, other.getTransform().position.x);
}

TEST_F(PhysicsRigidCharacter3DTest, BlocksOtherRigidCharacters) {
    PhysicsWorld3D world({}, backend);
    addFloor(world);
    RigidCharacter3D walker(world, {.shape = standing(1.8F), .position = {0.0F, 0.0F, 0.0F}});
    RigidCharacter3D standingStill(world, {.shape = standing(1.8F), .position = {2.0F, 0.0F, 0.0F}, .friction = 1.0F});
    run(world, 10);
    walk(world, walker, 1.0F, 120);

    const float gap = standingStill.getTransform().position.x - walker.getTransform().position.x;
    EXPECT_GT(gap, 0.55F);
}

} // namespace haylen::physics3d
