#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>
#include <memory>
#include <stdexcept>

#include "2d/physics/box2d/Backend2D.hpp"
#include "haylen/2d/physics/ForceField2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "support/AllocationTracker.hpp"

namespace haylen::physics2d {

class ForceField2DTest : public ::testing::Test {
  protected:
    void simulate(PhysicsWorld2D& world, float seconds) {
        for (int step = 0; step < static_cast<int>(seconds * 60.0F); ++step) {
            world.step(1.0F / 60.0F);
        }
    }

    Body2D ball(PhysicsWorld2D& world, math::Vec2 position, std::uint32_t category = 1) {
        Body2D body = world.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Circle{10.0F}), .filter = {.category = category}, .position = position});
        return body;
    }

    std::shared_ptr<box2d::Backend2D> backend = std::make_shared<box2d::Backend2D>();
};

TEST_F(ForceField2DTest, RadialFieldsPullWhatTheirMaskSees) {
    PhysicsWorld2D space({.gravity = {}}, backend);
    ForceField2D magnet(space, {.kind = ForceField2D::Kind::Radial, .radius = 500.0F, .strength = 2000.0F, .linearDrag = 2.0F, .filter = {.mask = 1}});
    Body2D metal = ball(space, {300.0F, 0.0F});
    Body2D wood = ball(space, {-300.0F, 0.0F}, 2);
    simulate(space, 3.0F);
    EXPECT_LT(metal.getPosition().getLength(), 40.0F);
    EXPECT_NEAR(wood.getPosition().x, -300.0F, 0.01F);
    EXPECT_EQ(magnet.getBodyCount(), 1U);

    // A negative strength pushes away, and a disabled field does nothing.
    magnet.setStrength(-2000.0F);
    simulate(space, 1.0F);
    EXPECT_GT(metal.getPosition().getLength(), 100.0F);
    magnet.setEnabled(false);
    const math::Vec2 resting = metal.getPosition();
    metal.setLinearVelocity({});
    simulate(space, 1.0F);
    EXPECT_EQ(metal.getPosition(), resting);
    EXPECT_THROW(ForceField2D(space, {}), std::invalid_argument);
    EXPECT_THROW(ForceField2D(space, {.radius = 10.0F, .falloff = ForceField2D::Falloff::InverseSquare}), std::invalid_argument);
}

TEST_F(ForceField2DTest, GroupsDecideLikeCollisions) {
    // A field leaves out the bodies of its own negative group even inside its mask and pulls those of its positive group even outside its mask, as shapes collide.
    for (const int group : {-1, 1}) {
        PhysicsWorld2D space({.gravity = {}}, backend);
        ForceField2D magnet(space, {.kind = ForceField2D::Kind::Radial, .radius = 500.0F, .strength = 2000.0F, .filter = {.mask = group > 0 ? std::uint32_t{2} : ~std::uint32_t{0}, .group = group}});
        Body2D member = space.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Circle{10.0F}), .filter = {.group = group}, .position = {300.0F, 0.0F}});
        simulate(space, 1.0F);
        EXPECT_EQ(member.getPosition().x < 290.0F, group > 0);
    }
}

TEST_F(ForceField2DTest, CircularOrbitsKeepTheirRadius) {
    // A body launched at the circular speed of an inverse square field stays near its radius for a whole orbit, like a moon around a planet.
    PhysicsWorld2D space({.gravity = {}, .subSteps = 8}, backend);
    const float surface = 100.0F;
    const float gravity = 800.0F;
    ForceField2D planet(space, {.kind = ForceField2D::Kind::Radial, .radius = 2000.0F, .strength = gravity, .falloff = ForceField2D::Falloff::InverseSquare, .minDistance = surface});
    const float orbit = 300.0F;
    const float speed = std::sqrt(gravity * surface * surface / orbit);
    Body2D moon = space.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Circle{4.0F}), .position = {orbit, 0.0F}, .linearVelocity = {0.0F, speed}});
    const float period = 2.0F * 3.14159265F * orbit / speed;
    for (int step = 0; step < static_cast<int>(period * 60.0F); ++step) {
        space.step(1.0F / 60.0F);
        EXPECT_NEAR(moon.getPosition().getLength(), orbit, orbit * 0.05F);
    }
}

TEST_F(ForceField2DTest, WindPushesLightBodiesHarder) {
    // A force field pushes every body with the same force, so the lighter body moves further, and an acceleration field moves both alike.
    PhysicsWorld2D space({.gravity = {}}, backend);
    ForceField2D wind(space, {.kind = ForceField2D::Kind::Directional, .size = {4000.0F, 400.0F}, .strength = 40.0F, .direction = {1.0F, 0.0F}, .acceleration = false});
    Body2D light = space.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Box{{20.0F, 20.0F}}), .material = {.density = 0.5F}, .position = {0.0F, -100.0F}});
    Body2D heavy = space.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Box{{20.0F, 20.0F}}), .material = {.density = 2.0F}, .position = {0.0F, 100.0F}});
    simulate(space, 1.0F);
    EXPECT_NEAR(light.getLinearVelocity().x / heavy.getLinearVelocity().x, 4.0F, 0.2F);

    ForceField2D vortex(space, {.kind = ForceField2D::Kind::Vortex, .position = {0.0F, 2000.0F}, .radius = 500.0F, .strength = 500.0F});
    Body2D leaf = ball(space, {200.0F, 2000.0F});
    simulate(space, 0.2F);
    EXPECT_GT(leaf.getLinearVelocity().y, 50.0F);
}

TEST_F(ForceField2DTest, WindFieldsCarryLightBodiesUpToTheWindSpeed) {
    // The air resists a body by the speed between them, so a plate drifts at about the speed of the wind and never faster, a heavy ball of the same size barely moves, and lift turns the push of a tilted plate across the wind.
    PhysicsWorld2D space({.gravity = {}}, backend);
    ForceField2D wind(space, {.kind = ForceField2D::Kind::Wind, .size = {4000.0F, 4000.0F}, .strength = 300.0F});
    Body2D plate = space.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Box{{60.0F, 6.0F}}), .material = {.density = 2.5F}, .position = {-1000.0F, 0.0F}, .rotation = 1.5707963F});
    Body2D boulder = space.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Circle{30.0F}), .material = {.density = 20.0F}, .position = {-1000.0F, 400.0F}});
    simulate(space, 3.0F);
    EXPECT_GT(plate.getLinearVelocity().x, 200.0F);
    EXPECT_LT(plate.getLinearVelocity().x, 310.0F);
    EXPECT_LT(boulder.getLinearVelocity().x, plate.getLinearVelocity().x * 0.5F);
    EXPECT_EQ(wind.getBodyCount(), 2U);

    PhysicsWorld2D tilted({.gravity = {}}, backend);
    ForceField2D sail(tilted, {.kind = ForceField2D::Kind::Wind, .size = {4000.0F, 4000.0F}, .strength = 300.0F, .lift = 1.0F});
    Body2D leaf = tilted.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Box{{60.0F, 6.0F}}), .material = {.density = 2.5F}, .rotation = 0.4F, .locks = {.rotation = true}});
    simulate(tilted, 1.0F);
    EXPECT_GT(std::abs(leaf.getLinearVelocity().y), 20.0F);
    sail.setLift(0.0F);
    sail.setAirDrag(0.5F);
    EXPECT_FLOAT_EQ(sail.getOptions().airDrag, 0.5F);
    EXPECT_THROW(sail.setAirDrag(-1.0F), std::invalid_argument);
    EXPECT_THROW(sail.setLift(std::nanf("")), std::invalid_argument);
}

TEST_F(ForceField2DTest, BuoyancyFloatsBodiesAtTheirDensity) {
    // In water of density 1, a box of density 0.5 floats with half its height under the surface, and a box of density 2 sinks.
    PhysicsWorld2D world({.subSteps = 8}, backend);
    static_cast<void>(world.addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(CollisionShape2D::Box{{2000.0F, 40.0F}}), .position = {0.0F, 520.0F}}));
    ForceField2D water(world, {.kind = ForceField2D::Kind::Buoyancy, .position = {0.0F, 250.0F}, .size = {2000.0F, 500.0F}, .density = 1.0F, .linearDrag = 2.0F, .angularDrag = 2.0F});
    Body2D cork = world.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Box{{64.0F, 64.0F}}), .material = {.density = 0.5F}, .position = {-200.0F, -100.0F}, .locks = {.rotation = true}});
    Body2D stone = world.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Box{{64.0F, 64.0F}}), .material = {.density = 2.0F}, .position = {200.0F, -100.0F}});
    simulate(world, 8.0F);
    EXPECT_NEAR(cork.getPosition().y, 0.0F, 3.0F);
    EXPECT_NEAR(stone.getPosition().y, 468.0F, 3.0F);
    EXPECT_THROW(ForceField2D(world, {.kind = ForceField2D::Kind::Buoyancy, .radius = 100.0F}), std::invalid_argument);

    // Setting what the water has already wakes nothing, and a cork that sleeps on it falls once the water moves away.
    cork.setAwake(false);
    water.setDensity(1.0F);
    water.setPosition({0.0F, 250.0F});
    EXPECT_FALSE(cork.isAwake());
    water.setPosition({5000.0F, 250.0F});
    simulate(world, 0.5F);
    EXPECT_GT(cork.getPosition().y, 40.0F);
    water.setPosition({0.0F, 250.0F});
    simulate(world, 8.0F);
    EXPECT_NEAR(cork.getPosition().y, 0.0F, 3.0F);

    // A cork that sleeps on the water falls once the water goes.
    cork.setAwake(false);
    water.remove();
    simulate(world, 1.0F);
    EXPECT_GT(cork.getPosition().y, 100.0F);
}

// Water of thick drag stops what is far lighter than it at the speed of its flow instead of throwing it back and forth.
TEST_F(ForceField2DTest, NeverDragsALightBodyPastTheSpeedOfTheWater) {
    PhysicsWorld2D world({.gravity = {}}, backend);
    const ForceField2D river(world, {.kind = ForceField2D::Kind::Buoyancy, .size = {2000.0F, 2000.0F}, .density = 1.0F, .linearDrag = 4.0F, .angularDrag = 200.0F, .flow = {60.0F, 0.0F}});
    Body2D feather = world.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Box{{40.0F, 40.0F}}), .material = {.density = 0.01F}, .angularVelocity = 2.0F});
    for (int step = 0; step < 60; ++step) {
        world.step(1.0F / 60.0F);
        ASSERT_GE(feather.getLinearVelocity().x, 0.0F);
        ASSERT_LE(feather.getLinearVelocity().x, 60.5F);
        ASSERT_GE(feather.getAngularVelocity(), -0.01F);
    }

    EXPECT_NEAR(feather.getLinearVelocity().x, 60.0F, 0.5F);
    EXPECT_NEAR(feather.getAngularVelocity(), 0.0F, 0.01F);
}

TEST_F(ForceField2DTest, FloatsManyBodiesWithoutAllocating) {
    PhysicsWorld2D world({}, backend);
    const ForceField2D water(world, {.kind = ForceField2D::Kind::Buoyancy, .position = {0.0F, 250.0F}, .size = {4000.0F, 500.0F}, .density = 1.0F, .linearDrag = 2.0F});
    for (int index = 0; index < 60; ++index) {
        const math::Vec2 place{static_cast<float>(index) * 50.0F - 1500.0F, 0.0F};
        const CollisionShape2D::Geometry geometry = index % 3 == 0 ? CollisionShape2D::Geometry(CollisionShape2D::Circle{16.0F}) : index % 3 == 1 ? CollisionShape2D::Geometry(CollisionShape2D::Box{{32.0F, 32.0F}}) : CollisionShape2D::Geometry(CollisionShape2D::Capsule{.first = {-8.0F, 0.0F}, .second = {8.0F, 0.0F}, .radius = 10.0F});
        world.addBody({.shape = CollisionShape2D::make(geometry), .material = {.density = 0.5F}, .position = place});
    }

    simulate(world, 1.0F);
    const test::AllocationTracker tracker;
    simulate(world, 0.5F);
    EXPECT_EQ(tracker.getAllocations(), 0U);
    EXPECT_EQ(water.getBodyCount(), 60U);
}

// A ball in the hold of a boat stays while the same ball outside drifts off, until the hold moves away with the boat. The field keeps its other rectangles once the boat is gone.
TEST_F(ForceField2DTest, LeavesAloneWhatLiesInItsExclusions) {
    PhysicsWorld2D sea({.gravity = {}}, backend);
    const auto wall = [](math::Vec2 size, math::Vec2 position) { return CollisionShape2D::Child{.shape = CollisionShape2D::make(CollisionShape2D::Box{size}), .position = position}; };
    Body2D boat = sea.addBody({.type = Body2D::Type::Kinematic, .shape = CollisionShape2D::make(CollisionShape2D::Compound{{wall({200.0F, 10.0F}, {0.0F, 45.0F})}}), .linearVelocity = {120.0F, 0.0F}});
    const Body2D dry = ball(sea, {0.0F, 20.0F});
    const Body2D wet = ball(sea, {0.0F, 200.0F});
    const Body2D sheltered = ball(sea, {-300.0F, 0.0F});
    ForceField2D current(sea, {.kind = ForceField2D::Kind::Directional, .size = {4000.0F, 4000.0F}, .strength = 300.0F, .direction = {0.0F, -1.0F}, .exclusions = {{.body = boat, .position = {0.0F, 10.0F}, .size = {400.0F, 60.0F}}, {.position = {-300.0F, 0.0F}, .rotation = 0.5F, .size = {80.0F, 80.0F}}}});
    simulate(sea, 1.0F);
    EXPECT_EQ(dry.getPosition(), (math::Vec2{0.0F, 20.0F}));
    EXPECT_EQ(sheltered.getPosition(), (math::Vec2{-300.0F, 0.0F}));
    EXPECT_LT(wet.getPosition().y, 100.0F);
    EXPECT_EQ(current.getBodyCount(), 1U);

    // The boat sailed on, so the current reaches where its hold was.
    simulate(sea, 1.0F);
    EXPECT_LT(dry.getPosition().y, 10.0F);

    boat.remove();
    current.setExclusions(current.getOptions().exclusions);
    EXPECT_EQ(current.getOptions().exclusions.size(), 1U);
    EXPECT_THROW(current.setExclusions({{.position = {0.0F, 0.0F}}}), std::invalid_argument);
    EXPECT_THROW(current.setExclusions({{.body = boat, .size = {10.0F, 10.0F}}}), std::invalid_argument);
}

} // namespace haylen::physics2d
