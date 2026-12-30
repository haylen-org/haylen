#include <gtest/gtest.h>

#include <algorithm>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "3d/physics/jolt/Backend3D.hpp"
#include "haylen/3d/physics/Explosion3D.hpp"
#include "haylen/3d/physics/ForceField3D.hpp"
#include "haylen/3d/physics/Grabber3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "support/AllocationTracker.hpp"

namespace haylen::physics3d {

class PhysicsHelper3DTest : public ::testing::Test {
  protected:
    static constexpr float kStep = 1.0F / 60.0F;

    [[nodiscard]] std::shared_ptr<const CollisionShape3D> make(CollisionShape3D::Geometry geometry, float density = 1000.0F) const {
        return backend->createShape({.geometry = std::move(geometry), .density = density});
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

    std::shared_ptr<jolt::Backend3D> backend = std::make_shared<jolt::Backend3D>();
    std::shared_ptr<const CollisionShape3D> ball = make(CollisionShape3D::Sphere{.radius = 0.25F});
};

TEST_F(PhysicsHelper3DTest, PullsTowardTheCenterOfARadialFieldAndSwirlsAroundAVortex) {
    PhysicsWorld3D world({.gravity = {}}, backend);
    const Body3D pulled = world.addBody({.shape = ball, .position = {4.0F, 0.0F, 0.0F}, .linearDamping = 0.0F});
    const Body3D swirled = world.addBody({.shape = ball, .position = {0.0F, 0.0F, 30.0F}, .linearDamping = 0.0F});
    ForceField3D planet(world, {.kind = ForceField3D::Kind::Radial, .radius = 10.0F, .strength = 5.0F});
    ForceField3D vortex(world, {.kind = ForceField3D::Kind::Vortex, .position = {0.0F, 0.0F, 28.0F}, .radius = 5.0F, .strength = 2.0F, .direction = {0.0F, 1.0F, 0.0F}});

    run(world, 30);
    EXPECT_NEAR(pulled.getLinearVelocity().x, -2.5F, 0.05F);
    EXPECT_GT(swirled.getLinearVelocity().x, 0.5F);
    EXPECT_NEAR(swirled.getLinearVelocity().y, 0.0F, 1.0e-4F);
    EXPECT_EQ(planet.getBodyCount(), 1U);
}

TEST_F(PhysicsHelper3DTest, ReplacesTheGravityOfTheWorldInsideAnAreaOfOtherGravity) {
    PhysicsWorld3D world({}, backend);
    const Body3D floating = world.addBody({.shape = ball, .position = {0.0F, 0.0F, 0.0F}, .linearDamping = 0.0F});
    const Body3D falling = world.addBody({.shape = ball, .position = {20.0F, 0.0F, 0.0F}, .linearDamping = 0.0F});
    ForceField3D upside(world, {.kind = ForceField3D::Kind::Directional, .size = {4.0F, 40.0F, 4.0F}, .strength = 2.0F, .direction = {0.0F, 1.0F, 0.0F}, .replaceGravity = true});

    run(world, 60);
    EXPECT_NEAR(floating.getLinearVelocity().y, 2.0F, 0.05F);
    EXPECT_LT(falling.getLinearVelocity().y, -9.0F);
}

// A crate of wood floats with about half of it under the surface, and a stone of the same size sinks.
TEST_F(PhysicsHelper3DTest, FloatsLightBodiesAndSinksHeavyOnesInWater) {
    PhysicsWorld3D world({}, backend);
    const Body3D wood = world.addBody({.shape = make(CollisionShape3D::Box{.size = {1.0F, 1.0F, 1.0F}}, 500.0F), .position = {0.0F, 2.0F, 0.0F}});
    const Body3D stone = world.addBody({.shape = make(CollisionShape3D::Box{.size = {1.0F, 1.0F, 1.0F}}, 2500.0F), .position = {3.0F, 2.0F, 0.0F}});
    ForceField3D water(world, {.kind = ForceField3D::Kind::Buoyancy, .position = {0.0F, -5.0F, 0.0F}, .size = {20.0F, 10.0F, 20.0F}, .linearDrag = 0.5F, .angularDrag = 0.05F});

    run(world, 600);
    EXPECT_NEAR(wood.getPosition().y, 0.0F, 0.1F);
    EXPECT_LT(stone.getPosition().y, -8.0F);
}

TEST_F(PhysicsHelper3DTest, DragsBodiesTowardTheVelocityOfTheWind) {
    PhysicsWorld3D world({.gravity = {}}, backend);
    const Body3D leaf = world.addBody({.shape = ball, .linearDamping = 0.0F});
    ForceField3D wind(world, {.kind = ForceField3D::Kind::Wind, .size = {100.0F, 100.0F, 100.0F}, .strength = 6.0F, .direction = {1.0F, 0.0F, 0.0F}, .airDrag = 2.0F});

    run(world, 300);
    EXPECT_NEAR(leaf.getLinearVelocity().x, 6.0F, 0.05F);
}

// Water floats a crate without waking it, so a crate that floats in still water falls asleep, and a change of the water or of the crate wakes it.
TEST_F(PhysicsHelper3DTest, LetsACrateThatFloatsInStillWaterFallAsleep) {
    PhysicsWorld3D world({}, backend);
    Body3D crate = world.addBody({.shape = make(CollisionShape3D::Box{.size = {1.0F, 1.0F, 1.0F}}, 500.0F), .position = {0.0F, 0.0F, 0.0F}});
    ForceField3D water(world, {.kind = ForceField3D::Kind::Buoyancy, .position = {0.0F, -5.0F, 0.0F}, .size = {20.0F, 10.0F, 20.0F}, .linearDrag = 0.5F, .angularDrag = 0.05F});

    run(world, 600);
    ASSERT_FALSE(crate.isAwake());
    EXPECT_NEAR(crate.getPosition().y, 0.0F, 0.1F);

    ForceField3D::Options denser = water.getOptions();
    denser.density = 1200.0F;
    water.setOptions(denser);
    EXPECT_TRUE(crate.isAwake());

    run(world, 1200);
    ASSERT_FALSE(crate.isAwake());
    crate.setPosition({0.0F, 1.0F, 0.0F});
    EXPECT_TRUE(crate.isAwake());
}

// A field never wakes a body, so bodies that rest inside it fall asleep, and a change of the field wakes them.
TEST_F(PhysicsHelper3DTest, LetsBodiesSleepInsideAFieldAndWakesThemWhenItChanges) {
    PhysicsWorld3D world({}, backend);
    world.addBody({.type = Body3D::Type::Static, .shape = make(CollisionShape3D::Box{.size = {20.0F, 1.0F, 20.0F}}), .position = {0.0F, -0.5F, 0.0F}});
    const Body3D resting = world.addBody({.shape = ball, .position = {0.0F, 0.25F, 0.0F}});
    ForceField3D field(world, {.kind = ForceField3D::Kind::Directional, .radius = 5.0F, .strength = 1.0F, .linearDrag = 0.5F});

    run(world, 120);
    EXPECT_FALSE(resting.isAwake());
    ForceField3D::Options stronger = field.getOptions();
    stronger.strength = 3.0F;
    field.setOptions(stronger);
    EXPECT_TRUE(resting.isAwake());
}

TEST_F(PhysicsHelper3DTest, RefusesFieldsWithSentencesThatNameTheOption) {
    PhysicsWorld3D world({}, backend);
    EXPECT_EQ(refusal<std::invalid_argument>([&] { static_cast<void>(ForceField3D(world, {})); }), "A 3D force field needs a positive \"radius\" for a sphere or a positive \"size\" on every axis for a box.");
    EXPECT_EQ(refusal<std::invalid_argument>([&] { static_cast<void>(ForceField3D(world, {.kind = ForceField3D::Kind::Buoyancy, .radius = 2.0F})); }), "A 3D force field of water needs a box, whose top face is its surface. Give it a \"size\" instead of a \"radius\".");
    EXPECT_EQ(refusal<std::invalid_argument>([&] { static_cast<void>(ForceField3D(world, {.radius = 2.0F, .direction = {}})); }), "A 3D force field needs a finite \"strength\" and \"flow\" and a finite \"direction\" that is not zero.");
    EXPECT_EQ(refusal<std::invalid_argument>([&] { static_cast<void>(ForceField3D(world, {.radius = 2.0F, .falloff = ForceField3D::Falloff::InverseSquare})); }), "A 3D force field that fades with the inverse square of the distance needs a \"minDistance\" above zero.");
    EXPECT_EQ(refusal<std::invalid_argument>([&] { static_cast<void>(ForceField3D(world, {.radius = 2.0F, .linearDrag = -1.0F})); }), "The drags, the density and the minimum distance of a 3D force field must be finite numbers of zero or more.");
}

TEST_F(PhysicsHelper3DTest, PushesBodiesAwayFromABlastAndSparesTheOnesBehindOthers) {
    PhysicsWorld3D world({.gravity = {}}, backend);
    const Body3D near = world.addBody({.shape = ball, .position = {1.0F, 0.0F, 0.0F}});
    const Body3D shielded = world.addBody({.shape = ball, .position = {3.0F, 0.0F, 0.0F}});
    const Body3D aside = world.addBody({.shape = ball, .position = {0.0F, 0.0F, -2.0F}});

    const std::vector<Explosion3D::Hit> open = Explosion3D::explode(world, {.radius = 5.0F, .impulse = 10.0F, .falloff = Explosion3D::Falloff::None});
    EXPECT_EQ(open.size(), 3U);
    EXPECT_GT(near.getLinearVelocity().x, 0.0F);
    EXPECT_LT(aside.getLinearVelocity().z, 0.0F);
    EXPECT_NEAR(open.front().impulse.getLength(), 10.0F, 1.0e-3F);

    const std::vector<Explosion3D::Hit> covered = Explosion3D::explode(world, {.radius = 5.0F, .impulse = 10.0F, .occlusion = true});
    EXPECT_EQ(covered.size(), 2U);
    for (const Explosion3D::Hit& hit : covered) {
        EXPECT_NE(hit.body, shielded);
        EXPECT_NEAR((hit.body.getWorldCenter() - hit.point).getLength(), 0.25F, 1.0e-3F);
    }

    EXPECT_EQ(refusal<std::invalid_argument>([&] { static_cast<void>(Explosion3D::explode(world, {.radius = 0.0F})); }), "An explosion needs a positive and finite \"radius\" and a finite \"impulse\".");
}

// The center of a long beam lies past the radius, and the blast beside its end still throws it.
TEST_F(PhysicsHelper3DTest, PushesALongBodyByTheEndNextToTheBlast) {
    PhysicsWorld3D world({.gravity = {}}, backend);
    const Body3D beam = world.addBody({.shape = make(CollisionShape3D::Box{.size = {16.0F, 0.5F, 0.5F}}), .position = {8.0F, 0.0F, 1.0F}});
    const std::vector<Explosion3D::Hit> hits = Explosion3D::explode(world, {.radius = 5.0F, .impulse = 100.0F});
    ASSERT_EQ(hits.size(), 1U);
    EXPECT_GT(hits.front().impulse.z, 50.0F);
    EXPECT_GT(beam.getLinearVelocity().z, 0.0F);
}

TEST_F(PhysicsHelper3DTest, DragsABodyTowardItsTargetAndLetsGoWhenTheBodyGoes) {
    PhysicsWorld3D world({}, backend);
    Body3D crate = world.addBody({.shape = make(CollisionShape3D::Box{.size = {1.0F, 1.0F, 1.0F}}), .position = {0.0F, 2.0F, 0.0F}});
    Grabber3D hand(world, {});
    ASSERT_TRUE(hand.grab({.origin = {0.0F, 10.0F, 0.0F}, .direction = {0.0F, -1.0F, 0.0F}, .length = 20.0F}));
    EXPECT_TRUE(hand.isHolding());
    EXPECT_NEAR(hand.getHandle().y, 2.5F, 1.0e-3F);

    hand.moveTo({3.0F, 4.0F, 0.0F});
    run(world, 120);
    EXPECT_NEAR(hand.getHandle().x, 3.0F, 0.05F);
    EXPECT_NEAR(hand.getHandle().y, 4.0F, 0.05F);

    EXPECT_FALSE(hand.grab({.origin = {50.0F, 10.0F, 0.0F}, .direction = {0.0F, -1.0F, 0.0F}, .length = 20.0F}));
    crate.remove();
    world.step(kStep);
    EXPECT_FALSE(hand.isHolding());
    EXPECT_EQ(refusal<std::invalid_argument>([&] { static_cast<void>(Grabber3D(world, {.spring = {.frequency = 0.0F}})); }), "A 3D grabber needs a positive and finite \"strength\", and a \"spring\" with a positive and finite \"frequency\" and \"damping\".");
}

// A heavy plank held by the top of a light post at its corner turns far more easily at that point than its mass says, so the grabber pulls the point with the mass that it has there: the hand drags it a meter and holds it still without the point shaking.
TEST_F(PhysicsHelper3DTest, HoldsAHeavyBodyByAPointFarFromItsCenterWithoutShaking) {
    PhysicsWorld3D world({}, backend);
    CollisionShape3D::StaticCompound parts;
    parts.children.push_back({.shape = make(CollisionShape3D::Box{.size = {1.4F, 0.1F, 1.0F}}, 2500.0F)});
    parts.children.push_back({.shape = make(CollisionShape3D::Box{.size = {0.1F, 0.8F, 0.1F}}, 100.0F), .position = {0.65F, 0.45F, 0.45F}});
    const Body3D plank = world.addBody({.shape = make(parts), .position = {0.0F, 2.0F, 0.0F}, .gravityScale = 0.0F, .sleepEnabled = false});
    const math::Vec3 top{0.65F, 2.85F, 0.45F};
    Grabber3D hand(world, {.strength = 40.0F});
    hand.grab(plank, top);

    for (int step = 1; step <= 60; ++step) {
        hand.moveTo(top + math::Vec3{-static_cast<float>(step) / 60.0F, 0.0F, 0.0F});
        world.step(kStep);
    }

    run(world, 60);
    float wobble = 0.0F;
    for (int step = 0; step < 30; ++step) {
        world.step(kStep);
        wobble = std::max(wobble, plank.getVelocityAt(hand.getHandle()).getLength());
    }

    EXPECT_LT((hand.getHandle() - hand.getTarget()).getLength(), 0.01F);
    EXPECT_LT(wobble, 0.05F);
}

// A point beside a thin rod turns it thousands of times more easily than it moves it, so the grabber solves its pull in numbers that tell the two apart.
TEST_F(PhysicsHelper3DTest, HoldsAThinRodByAPointFarOutsideIt) {
    PhysicsWorld3D world({}, backend);
    const std::shared_ptr<const CollisionShape3D> thin = make(CollisionShape3D::Cylinder{.height = 2.0F, .radius = 0.02F});
    const math::Quat turn = math::Quat::fromAxisAngle(math::Vec3{1.0F, 2.0F, 3.0F}.getNormalized(), 0.8F);
    Body3D rod = world.addBody({.shape = thin, .rotation = turn, .gravityScale = 0.0F, .sleepEnabled = false});
    const math::Vec3 side = turn.rotate(math::Vec3::right());
    for (const float reach : {4.0F, 30.0F, 120.0F}) {
        SCOPED_TRACE(reach);
        rod.setTransform({.rotation = turn});
        rod.setLinearVelocity({});
        rod.setAngularVelocity({});
        Grabber3D hand(world, {});
        hand.grab(rod, side * reach);
        hand.moveTo(side * reach + math::Vec3{0.0F, 0.5F, 0.0F});
        run(world, 180);
        EXPECT_TRUE(hand.isHolding());
        EXPECT_LT((hand.getHandle() - hand.getTarget()).getLength(), 0.01F);
        EXPECT_LT(rod.getVelocityAt(hand.getHandle()).getLength(), 0.05F);
    }
}

// Fields and grabbers act through their step hooks in C++, so a step with them allocates nothing once their lists grew.
TEST_F(PhysicsHelper3DTest, StepsWithFieldsAndGrabbersWithoutAllocating) {
    PhysicsWorld3D world({.sleepEnabled = false}, backend);
    world.addBody({.type = Body3D::Type::Static, .shape = make(CollisionShape3D::Box{.size = {20.0F, 1.0F, 20.0F}}), .position = {0.0F, -0.5F, 0.0F}});
    for (int index = 0; index < 10; ++index) {
        world.addBody({.shape = ball, .position = {static_cast<float>(index) - 5.0F, 0.25F, 0.0F}});
    }

    ForceField3D wind(world, {.kind = ForceField3D::Kind::Wind, .size = {20.0F, 4.0F, 20.0F}, .strength = 1.0F, .direction = {1.0F, 0.0F, 0.0F}});
    Grabber3D hand(world, {});
    ASSERT_TRUE(hand.grab({.origin = {0.0F, 5.0F, 0.0F}, .direction = {0.0F, -1.0F, 0.0F}, .length = 10.0F}));
    hand.moveTo({0.0F, 1.0F, 0.0F});
    run(world, 10);

    const test::AllocationTracker tracker;
    run(world, 30);
    EXPECT_EQ(tracker.getTotal(), 0U);
    EXPECT_GT(wind.getBodyCount(), 0U);
}

} // namespace haylen::physics3d
