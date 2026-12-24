#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>

#include "3d/physics/jolt/Backend3D.hpp"
#include "haylen/3d/physics/Character3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/physics/RaycastHit3D.hpp"
#include "haylen/3d/physics/RigidCharacter3D.hpp"
#include "haylen/math/Math.hpp"
#include "support/AllocationTracker.hpp"

namespace haylen::physics3d {

class PhysicsCharacter3DTest : public ::testing::Test {
  protected:
    static constexpr float kStep = 1.0F / 60.0F;

    [[nodiscard]] std::shared_ptr<const CollisionShape3D> make(CollisionShape3D::Geometry geometry, float density = 1000.0F) const {
        return backend.createShape({.geometry = std::move(geometry), .density = density});
    }

    // A capsule of the height whose feet lie at the origin of the character.
    [[nodiscard]] std::shared_ptr<const CollisionShape3D> standing(float height) const {
        return make(CollisionShape3D::StaticCompound{.children = {{.shape = make(CollisionShape3D::Capsule{.height = height, .radius = 0.3F}), .position = {0.0F, height * 0.5F, 0.0F}}}});
    }

    // A floor whose top lies at zero, a hundred meters wide.
    Body3D addFloor(PhysicsWorld3D& world) const {
        return world.addBody({.type = Body3D::Type::Static, .shape = make(CollisionShape3D::Box{.size = {100.0F, 1.0F, 100.0F}}), .position = {0.0F, -0.5F, 0.0F}});
    }

    // A ramp whose top face starts at the origin and climbs toward positive x at the angle.
    Body3D addRamp(PhysicsWorld3D& world, float angle) const {
        const float half = 0.1F;
        const math::Vec3 center{5.0F * std::cos(angle) + half * std::sin(angle), 5.0F * std::sin(angle) - half * std::cos(angle), 0.0F};
        return world.addBody({.type = Body3D::Type::Static, .shape = make(CollisionShape3D::Box{.size = {10.0F, 2.0F * half, 4.0F}}), .position = center, .rotation = math::Quat::fromAxisAngle({0.0F, 0.0F, 1.0F}, angle)});
    }

    static void run(PhysicsWorld3D& world, int steps) {
        for (int step = 0; step < steps; ++step) {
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

    jolt::Backend3D backend;
};

TEST_F(PhysicsCharacter3DTest, FallsOntoTheFloorAndStandsOnIt) {
    PhysicsWorld3D world({}, backend);
    const Body3D floor = addFloor(world);
    Character3D hero(world, {.shape = standing(1.8F), .position = {0.0F, 2.0F, 0.0F}});
    EXPECT_FALSE(hero.isOnGround());

    run(world, 90);
    EXPECT_TRUE(hero.isOnGround());
    EXPECT_NEAR(hero.getTransform().position.y, 0.0F, 0.05F);
    EXPECT_NEAR(hero.getVelocity().y, 0.0F, 0.01F);
    ASSERT_TRUE(hero.getGround().body);
    EXPECT_EQ(*hero.getGround().body, floor);
    EXPECT_NEAR(hero.getGround().normal.y, 1.0F, 1.0e-3F);
}

// A character walks up a slope it can climb at the full speed of its velocity, along the surface of the slope, and stands on it without sliding once it stops.
TEST_F(PhysicsCharacter3DTest, WalksUpASlopeItCanClimbAtFullSpeedAndStandsOnIt) {
    const float angle = 30.0F * math::Math::kPi / 180.0F;
    PhysicsWorld3D world({}, backend);
    addFloor(world);
    addRamp(world, angle);
    Character3D hero(world, {.shape = standing(1.8F), .position = {-2.0F, 0.0F, 0.0F}});
    run(world, 10);
    hero.setVelocity({3.0F, 0.0F, 0.0F});
    run(world, 90);

    // The round bottom of the capsule touches the slope, so the feet stand above the surface under them by the radius over the cosine of the slope, less the radius.
    const float lift = 0.3F / std::cos(angle) - 0.3F;
    const math::Vec3 before = hero.getTransform().position;
    run(world, 30);
    const math::Vec3 after = hero.getTransform().position;
    EXPECT_NEAR((after - before).getLength(), 3.0F * 30.0F * kStep, 0.02F);
    EXPECT_NEAR(after.y, after.x * std::tan(angle) + lift, 0.02F);
    EXPECT_TRUE(hero.isOnGround());

    hero.setVelocity({});
    run(world, 120);
    EXPECT_NEAR(hero.getTransform().position.x, after.x, 0.01F);
    EXPECT_TRUE(hero.isOnGround());
}

// A slope steeper than the slope of the character holds it as a wall does.
TEST_F(PhysicsCharacter3DTest, StopsAtASlopeSteeperThanItsOwn) {
    PhysicsWorld3D world({}, backend);
    addFloor(world);
    addRamp(world, 60.0F * math::Math::kPi / 180.0F);
    Character3D hero(world, {.shape = standing(1.8F), .position = {-2.0F, 0.0F, 0.0F}});
    run(world, 10);
    hero.setVelocity({3.0F, 0.0F, 0.0F});
    run(world, 120);
    EXPECT_LT(hero.getTransform().position.y, 0.6F);
    EXPECT_LT(hero.getTransform().position.x, 0.6F);
}

// A character that jumps under a ceiling falls at once instead of hanging there until gravity used up its jump, and one that runs into a wall keeps only what goes along the wall.
TEST_F(PhysicsCharacter3DTest, LosesTheVelocityThatAWallOrACeilingStops) {
    PhysicsWorld3D world({}, backend);
    addFloor(world);
    world.addBody({.type = Body3D::Type::Static, .shape = make(CollisionShape3D::Box{.size = {4.0F, 1.0F, 4.0F}}), .position = {0.0F, 2.6F, 0.0F}});
    world.addBody({.type = Body3D::Type::Static, .shape = make(CollisionShape3D::Box{.size = {1.0F, 4.0F, 40.0F}}), .position = {12.0F, 2.0F, 0.0F}});
    Character3D jumper(world, {.shape = standing(1.8F)});
    Character3D runner(world, {.shape = standing(1.8F), .position = {10.0F, 0.0F, 0.0F}});
    run(world, 5);
    jumper.setVelocity({0.0F, 8.0F, 0.0F});
    runner.setVelocity({4.0F, 0.0F, 1.0F});

    run(world, 6);
    EXPECT_LT(jumper.getVelocity().y, 0.0F);
    EXPECT_GT(jumper.getTransform().position.y, 0.1F);
    run(world, 54);
    EXPECT_TRUE(jumper.isOnGround());
    EXPECT_NEAR(runner.getVelocity().x, 0.0F, 0.01F);
    EXPECT_NEAR(runner.getVelocity().z, 1.0F, 0.01F);
}

// A teleport shows at once, without a slide from the old place, in a world that blends what it draws.
TEST_F(PhysicsCharacter3DTest, DrawsATeleportWhereItEnds) {
    PhysicsWorld3D world({.interpolate = true}, backend);
    addFloor(world);
    Character3D hero(world, {.shape = standing(1.8F)});
    RigidCharacter3D other(world, {.shape = standing(1.8F), .position = {0.0F, 0.0F, 5.0F}});
    run(world, 3);

    hero.setTransform({.position = {20.0F, 0.0F, 0.0F}});
    other.setTransform({.position = {20.0F, 0.0F, 5.0F}});
    ASSERT_TRUE(hero.getBody());
    EXPECT_EQ(world.getInterpolatedTransform(*hero.getBody(), 0.0F).position.x, 20.0F);
    EXPECT_EQ(world.getInterpolatedTransform(other.getBody(), 0.0F).position.x, 20.0F);
}

TEST_F(PhysicsCharacter3DTest, StepsUpStairsWithinItsStepHeightAndNotTallerOnes) {
    for (const float height : {0.3F, 0.6F}) {
        PhysicsWorld3D world({}, backend);
        addFloor(world);
        world.addBody({.type = Body3D::Type::Static, .shape = make(CollisionShape3D::Box{.size = {4.0F, height, 4.0F}}), .position = {3.0F, height * 0.5F, 0.0F}});
        Character3D hero(world, {.shape = standing(1.8F), .position = {-1.0F, 0.0F, 0.0F}});
        run(world, 10);
        hero.setVelocity({2.0F, 0.0F, 0.0F});
        run(world, 120);

        if (height < 0.4F) {
            EXPECT_GT(hero.getTransform().position.x, 2.0F);
            EXPECT_NEAR(hero.getTransform().position.y, height, 0.05F);
        } else {
            EXPECT_LT(hero.getTransform().position.x, 0.8F);
            EXPECT_NEAR(hero.getTransform().position.y, 0.0F, 0.05F);
        }
    }
}

// The round bottom of a capsule meets an edge above the step within the slope of the character, so a character mounts edges up to its step height and the reach of its round bottom, here 0.4 + 0.3 * (1 - cos 50 degrees), about 0.507 meters.
TEST_F(PhysicsCharacter3DTest, MountsEdgesUpToItsStepHeightAndTheReachOfItsRoundBottom) {
    for (const float height : {0.45F, 0.55F}) {
        PhysicsWorld3D world({}, backend);
        addFloor(world);
        world.addBody({.type = Body3D::Type::Static, .shape = make(CollisionShape3D::Box{.size = {4.0F, height, 4.0F}}), .position = {3.0F, height * 0.5F, 0.0F}});
        Character3D hero(world, {.shape = standing(1.8F), .position = {-1.0F, 0.0F, 0.0F}});
        run(world, 10);
        hero.setVelocity({2.0F, 0.0F, 0.0F});
        run(world, 120);

        if (height < 0.5F) {
            EXPECT_GT(hero.getTransform().position.x, 2.0F);
            EXPECT_NEAR(hero.getTransform().position.y, height, 0.05F);
        } else {
            EXPECT_LT(hero.getTransform().position.x, 0.8F);
            EXPECT_NEAR(hero.getTransform().position.y, 0.0F, 0.05F);
        }
    }
}

TEST_F(PhysicsCharacter3DTest, RidesAMovingPlatformWithItsVelocity) {
    PhysicsWorld3D world({}, backend);
    Body3D platform = world.addBody({.type = Body3D::Type::Kinematic, .shape = make(CollisionShape3D::Box{.size = {6.0F, 0.2F, 6.0F}}), .position = {0.0F, -0.1F, 0.0F}});
    Character3D hero(world, {.shape = standing(1.8F), .position = {0.0F, 0.0F, 0.0F}});
    run(world, 10);
    platform.setLinearVelocity({2.0F, 0.0F, 0.0F});
    run(world, 60);

    EXPECT_NEAR(hero.getTransform().position.x, platform.getPosition().x, 0.1F);
    EXPECT_TRUE(hero.isOnGround());
    EXPECT_NEAR(hero.getGround().velocity.x, 2.0F, 0.05F);
    EXPECT_NEAR(hero.getVelocity().x, 0.0F, 0.05F);
}

// A character that crouches under a low ceiling cannot stand up there, and stands up once it walked out from under it.
TEST_F(PhysicsCharacter3DTest, RefusesAShapeThatDoesNotFitUnderALowCeiling) {
    PhysicsWorld3D world({}, backend);
    addFloor(world);
    world.addBody({.type = Body3D::Type::Static, .shape = make(CollisionShape3D::Box{.size = {4.0F, 0.2F, 4.0F}}), .position = {0.0F, 1.3F, 0.0F}});
    Character3D hero(world, {.shape = standing(1.0F), .position = {0.0F, 0.0F, 0.0F}});
    run(world, 10);

    EXPECT_FALSE(hero.setShape(standing(1.8F)));
    EXPECT_EQ(hero.getOptions().shape->getBounds().max.y, standing(1.0F)->getBounds().max.y);
    hero.setTransform({.position = {6.0F, 0.0F, 0.0F}});
    EXPECT_TRUE(hero.setShape(standing(1.8F)));
}

TEST_F(PhysicsCharacter3DTest, PushesLightBodiesAndBlocksOtherCharacters) {
    PhysicsWorld3D world({}, backend);
    addFloor(world);
    // A crate taller than any edge the character mounts, of 12.5 kilograms, which the character pushes instead of climbing.
    const Body3D crate = world.addBody({.shape = make(CollisionShape3D::Box{.size = {0.5F, 1.0F, 0.5F}}, 50.0F), .position = {1.5F, 0.5F, 0.0F}});
    Character3D hero(world, {.shape = standing(1.8F), .position = {0.0F, 0.0F, 0.0F}});
    Character3D guard(world, {.shape = standing(1.8F), .position = {0.0F, 0.0F, 3.0F}});
    Character3D walker(world, {.shape = standing(1.8F), .position = {0.0F, 0.0F, 6.0F}});
    run(world, 10);
    hero.setVelocity({2.0F, 0.0F, 0.0F});
    walker.setVelocity({0.0F, 0.0F, -2.0F});

    float closest = 3.0F;
    for (int step = 0; step < 120; ++step) {
        world.step(kStep);
        closest = std::min(closest, (walker.getTransform().position - guard.getTransform().position).getLength());
    }

    EXPECT_GT(closest, 0.55F);
    EXPECT_LT(closest, 0.7F);
    EXPECT_GT(crate.getPosition().x, 1.8F);
}

// The body of a character is a body of the world, so a falling ball lands on the character, a ray finds it and the count of bodies holds it until the character goes.
TEST_F(PhysicsCharacter3DTest, HasABodyThatBodiesAndQueriesMeet) {
    PhysicsWorld3D world({}, backend);
    addFloor(world);
    auto hero = std::make_unique<Character3D>(world, Character3D::Options{.shape = standing(1.8F)});
    ASSERT_TRUE(hero->getBody());
    const Body3D body = *hero->getBody();
    EXPECT_EQ(body.getType(), Body3D::Type::Kinematic);
    EXPECT_EQ(world.getStats().bodies, 2);

    const Body3D ball = world.addBody({.shape = make(CollisionShape3D::Sphere{.radius = 0.2F}), .position = {0.0F, 4.0F, 0.0F}});
    run(world, 120);
    EXPECT_GT(ball.getPosition().y, 1.8F);

    const std::optional<RaycastHit3D> hit = world.raycast({.origin = {0.0F, 1.0F, 5.0F}, .direction = {0.0F, 0.0F, -1.0F}, .length = 10.0F});
    ASSERT_TRUE(hit);
    EXPECT_EQ(hit->body, body);

    Body3D handle = body;
    EXPECT_EQ(refusal<std::logic_error>([&] { handle.destroy(); }), "The body of a 3D character belongs to the character. Change it through the character.");
    EXPECT_EQ(refusal<std::logic_error>([&] { handle.setType(Body3D::Type::Dynamic); }), "The body of a 3D character belongs to the character. Change it through the character.");
    EXPECT_EQ(refusal<std::logic_error>([&] { handle.setShape(standing(1.0F)); }), "The body of a 3D character belongs to the character. Change it through the character.");

    hero.reset();
    run(world, 2);
    EXPECT_FALSE(body.isValid());
    EXPECT_EQ(world.getStats().bodies, 2);
}

// A character that crouches takes its body down with it, unless the body has a shape of its own, and a character made without a body lets bodies and rays pass through it.
TEST_F(PhysicsCharacter3DTest, SwitchesItsBodyWithItsShapeOrGoesWithoutOne) {
    PhysicsWorld3D world({}, backend);
    addFloor(world);
    Character3D hero(world, {.shape = standing(1.8F)});
    ASSERT_TRUE(hero.getBody());
    ASSERT_TRUE(hero.setShape(standing(1.0F)));
    EXPECT_EQ(hero.getBody()->getShape()->getBounds().max.y, standing(1.0F)->getBounds().max.y);

    const std::shared_ptr<const CollisionShape3D> pillar = make(CollisionShape3D::Box{.size = {0.4F, 2.0F, 0.4F}});
    Character3D guard(world, {.shape = standing(1.8F), .position = {3.0F, 0.0F, 0.0F}, .innerShape = pillar});
    ASSERT_TRUE(guard.setShape(standing(1.0F)));
    EXPECT_EQ(guard.getBody()->getShape(), pillar);

    Character3D ghost(world, {.shape = standing(1.8F), .position = {-3.0F, 0.0F, 0.0F}, .innerBody = false});
    EXPECT_FALSE(ghost.getBody());
    const Body3D ball = world.addBody({.shape = make(CollisionShape3D::Sphere{.radius = 0.2F}), .position = {-3.0F, 4.0F, 0.0F}});
    run(world, 120);
    EXPECT_LT(ball.getPosition().y, 0.5F);
    EXPECT_FALSE(world.raycast({.origin = {-3.0F, 1.0F, 5.0F}, .direction = {0.0F, 0.0F, -1.0F}, .length = 10.0F}));

    PhysicsWorld3D full({.maxBodies = 1}, backend);
    addFloor(full);
    EXPECT_EQ(refusal<std::length_error>([&] { static_cast<void>(Character3D(full, {.shape = standing(1.8F)})); }), "The 3D physics world holds \"maxBodies\" bodies already. Raise \"maxBodies\" in the \"physics3d\" section of \"haylen.json\" or in the options of the world, or destroy bodies it no longer needs.");
    EXPECT_TRUE(Character3D(full, {.shape = standing(1.8F), .innerBody = false}).isValid());
}

TEST_F(PhysicsCharacter3DTest, RefusesOptionsWithSentencesThatNameThem) {
    PhysicsWorld3D world({}, backend);
    EXPECT_EQ(refusal<std::invalid_argument>([&] { static_cast<void>(Character3D(world, {})); }), "A 3D character needs a shape, such as a capsule.");
    EXPECT_EQ(refusal<std::invalid_argument>([&] { static_cast<void>(Character3D(world, {.shape = standing(1.8F), .up = {0.0F, 2.0F, 0.0F}})); }), "The \"up\" direction of a 3D character must be a vector of length one.");
    EXPECT_EQ(refusal<std::invalid_argument>([&] { static_cast<void>(Character3D(world, {.shape = standing(1.8F), .maxSlopeAngle = 3.0F})); }), "The \"maxSlopeAngle\" of a 3D character must be an angle from 0 to a quarter turn, in radians.");
    EXPECT_EQ(refusal<std::invalid_argument>([&] { static_cast<void>(Character3D(world, {.shape = make(CollisionShape3D::Plane{})})); }), "A 3D character needs a shape with a volume, and a plane has none. Give it a capsule or a compound of convex shapes.");

    Character3D hero(world, {.shape = standing(1.8F)});
    Character3D::Options wider = hero.getOptions();
    wider.padding = 0.1F;
    EXPECT_EQ(refusal<std::invalid_argument>([&] { hero.setOptions(wider); }), "The \"padding\" and the \"predictiveDistance\" of a 3D character stay as it was made with. Make another character to change them.");
    hero.destroy();
    EXPECT_FALSE(hero.isValid());
    EXPECT_THROW(static_cast<void>(hero.getTransform()), std::logic_error);
}

TEST_F(PhysicsCharacter3DTest, WalksWithoutAllocatingOnceItsContactsGrew) {
    PhysicsWorld3D world({}, backend);
    addFloor(world);
    Character3D hero(world, {.shape = standing(1.8F)});
    hero.setVelocity({1.0F, 0.0F, 0.0F});
    run(world, 30);

    const test::AllocationTracker tracker;
    run(world, 30);
    EXPECT_EQ(tracker.getTotal(), 0U);
}

} // namespace haylen::physics3d
