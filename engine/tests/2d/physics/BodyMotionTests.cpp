#include <gtest/gtest.h>

#include <cmath>
#include <memory>
#include <numbers>
#include <stdexcept>
#include <vector>

#include "2d/physics/box2d/Backend2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"

namespace haylen::physics2d {

class BodyMotion2DTest : public ::testing::Test {
  protected:
    void simulate(float seconds) {
        for (int step = 0; step < static_cast<int>(seconds * 60.0F); ++step) {
            world.step(1.0F / 60.0F);
        }
    }

    Body2D floor(float y) {
        return world.addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(CollisionShape2D::Box{{4000.0F, 20.0F}}), .position = {0.0F, y}});
    }

    std::shared_ptr<box2d::Backend2D> backend = std::make_shared<box2d::Backend2D>();
    PhysicsWorld2D world{{}, backend};
};

TEST_F(BodyMotion2DTest, KinematicPlatformsMovedToTargetsCarryBodies) {
    // A platform driven by targets moves by velocity, so a crate on it rides along instead of falling through.
    Body2D platform = world.addBody({.type = Body2D::Type::Kinematic, .shape = CollisionShape2D::make(CollisionShape2D::Box{{200.0F, 20.0F}}), .position = {0.0F, 0.0F}});
    const Body2D crate = world.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Box{{32.0F, 32.0F}}), .position = {0.0F, -26.0F}});
    simulate(0.5F);

    for (int step = 1; step <= 60; ++step) {
        platform.moveTo({static_cast<float>(step) * 2.0F, -static_cast<float>(step) * 3.0F}, 0.0F, 1.0F / 60.0F);
        EXPECT_NEAR(platform.getLinearVelocity().y, -180.0F, 0.1F);
        world.step(1.0F / 60.0F);
    }

    EXPECT_NEAR(platform.getPosition().y, -180.0F, 0.1F);
    EXPECT_NEAR(crate.getPosition().y - platform.getPosition().y, -26.0F, 1.0F);
    EXPECT_NEAR(crate.getPosition().x - platform.getPosition().x, 0.0F, 2.0F);

    // A target the platform already holds stops it, and a move slower than the sleep threshold still moves it.
    const math::Vec2 stop = platform.getPosition();
    platform.moveTo(stop, 0.0F, 1.0F / 60.0F);
    world.step(1.0F / 60.0F);
    EXPECT_NEAR(math::Vec2::distance(platform.getPosition(), stop), 0.0F, 1e-3F);
    platform.moveTo(stop + math::Vec2{0.5F, 0.0F}, 0.0F, 1.0F);
    EXPECT_NEAR(platform.getLinearVelocity().x, 0.5F, 1e-3F);
    EXPECT_THROW(platform.moveTo({}, 0.0F, 0.0F), std::invalid_argument);
}

TEST_F(BodyMotion2DTest, ReportsTheVelocityOfWorldPoints) {
    PhysicsWorld2D space({.gravity = {}}, backend);
    const Body2D wheel = space.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Circle{50.0F}), .position = {0.0F, 0.0F}, .linearVelocity = {10.0F, 0.0F}, .angularVelocity = 2.0F});
    const math::Vec2 rim = wheel.getVelocityAt({0.0F, 50.0F});
    EXPECT_NEAR(rim.x, 10.0F - 100.0F, 0.01F);
    EXPECT_NEAR(rim.y, 0.0F, 0.01F);
}

TEST_F(BodyMotion2DTest, LowCentersOfMassTurnBodiesUpright) {
    // A box whose center of mass sits under its bottom rights itself from a 60 degree tilt, like a keel.
    floor(200.0F);
    Body2D tumbler = world.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Box{{60.0F, 60.0F}}), .position = {0.0F, 150.0F}, .rotation = std::numbers::pi_v<float> / 3.0F});
    Body2D::MassData data = tumbler.getMassData();
    EXPECT_NEAR(data.center.y, 0.0F, 1e-3F);
    tumbler.setCenterOfMass({0.0F, 40.0F});
    EXPECT_NEAR(tumbler.getCenterOfMass().y, 40.0F, 1e-3F);
    EXPECT_NEAR(tumbler.getMass(), data.mass, 1e-4F);
    simulate(3.0F);
    EXPECT_NEAR(std::remainder(tumbler.getRotation(), std::numbers::pi_v<float> / 2.0F), 0.0F, 0.05F);

    tumbler.setMass(data.mass * 2.0F);
    EXPECT_NEAR(tumbler.getInertia(), data.inertia * 2.0F, data.inertia * 0.01F);
    tumbler.resetMass();
    EXPECT_NEAR(tumbler.getMass(), data.mass, 1e-4F);
    EXPECT_NEAR(tumbler.getCenterOfMass().y, 0.0F, 1e-3F);
    EXPECT_THROW(tumbler.setMass(-1.0F), std::invalid_argument);
}

TEST_F(BodyMotion2DTest, KeepsAMassSetByHandUntilTheDensityOrTheShapeChanges) {
    Body2D crate = world.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Box{{60.0F, 60.0F}})});
    const float weight = crate.getMass();
    crate.setMassData({.mass = 5.0F, .center = {10.0F, 0.0F}, .inertia = 90000.0F});

    crate.setFilter({.category = 2, .mask = 2});
    crate.setEvents({.contact = false});
    crate.setMaterial({.friction = 0.1F});
    crate.setSensor(true);
    EXPECT_NEAR(crate.getMass(), 5.0F, 1e-4F);
    EXPECT_NEAR(crate.getCenterOfMass().x, 10.0F, 1e-3F);

    crate.setMaterial({.density = 2.0F});
    EXPECT_NEAR(crate.getMass(), weight * 2.0F, 1e-3F);
    EXPECT_NEAR(crate.getCenterOfMass().x, 0.0F, 1e-3F);
}

TEST_F(BodyMotion2DTest, KeepsItsShapeAndItsMassWhenANewShapeIsRefused) {
    Body2D crate = world.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Box{{60.0F, 60.0F}})});
    crate.setMass(7.0F);
    PhysicsWorld2D::State state;
    world.save(state);

    // A segment shorter than the linear slop has no length for the solver.
    EXPECT_THROW(crate.setShape(CollisionShape2D::make(CollisionShape2D::Segment{{0.0F, 0.0F}, {0.01F, 0.0F}})), std::invalid_argument);
    EXPECT_NEAR(crate.getMass(), 7.0F, 1e-4F);
    std::vector<Body2D> found;
    world.queryPoint({25.0F, 25.0F}, found);
    EXPECT_EQ(found, std::vector{crate});
    EXPECT_NO_THROW(world.restore(state));
}

TEST_F(BodyMotion2DTest, KeepsItsVelocityWhileItIsNotEnabled) {
    world.setGravity({});
    Body2D crate = world.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Box{{60.0F, 60.0F}}), .linearVelocity = {120.0F, 0.0F}, .angularVelocity = 1.0F});
    crate.setEnabled(false);
    simulate(1.0F);
    EXPECT_NEAR(crate.getPosition().x, 0.0F, 1e-4F);
    EXPECT_NEAR(crate.getLinearVelocity().x, 120.0F, 1e-3F);

    crate.setLinearVelocity({60.0F, 0.0F});
    PhysicsWorld2D::State state;
    world.save(state);
    crate.setLinearVelocity({});
    world.restore(state);
    crate.setEnabled(true);
    simulate(1.0F);
    EXPECT_NEAR(crate.getPosition().x, 60.0F, 0.1F);
    EXPECT_NEAR(crate.getAngularVelocity(), 1.0F, 1e-3F);
}

TEST_F(BodyMotion2DTest, RollingResistanceStopsBalls) {
    floor(100.0F);
    const std::shared_ptr<const CollisionShape2D> ball = CollisionShape2D::make(CollisionShape2D::Circle{20.0F});
    const Body2D rolling = world.addBody({.shape = ball, .position = {-500.0F, 60.0F}, .linearVelocity = {300.0F, 0.0F}});
    const Body2D braked = world.addBody({.shape = ball, .material = {.rollingResistance = 0.3F}, .position = {500.0F, 60.0F}, .linearVelocity = {300.0F, 0.0F}});
    EXPECT_FLOAT_EQ(braked.getMaterial().rollingResistance, 0.3F);
    simulate(4.0F);
    EXPECT_GT(std::abs(rolling.getLinearVelocity().x), 100.0F);
    EXPECT_LT(std::abs(braked.getLinearVelocity().x), 5.0F);
}

TEST_F(BodyMotion2DTest, FastRotationLetsWheelsSpinPastAnEighthOfATurnPerStep) {
    PhysicsWorld2D space({.gravity = {}}, backend);
    const std::shared_ptr<const CollisionShape2D> wheel = CollisionShape2D::make(CollisionShape2D::Circle{10.0F});
    const Body2D slow = space.addBody({.shape = wheel, .angularVelocity = 100.0F});
    const Body2D fast = space.addBody({.shape = wheel, .angularVelocity = 100.0F, .fastRotation = true});
    space.step(1.0F / 60.0F);
    EXPECT_LT(slow.getAngularVelocity(), 50.0F);
    EXPECT_NEAR(fast.getAngularVelocity(), 100.0F, 0.1F);
}

TEST_F(BodyMotion2DTest, ChangesMaterialsAndSleepWhileRunning) {
    // A box on a 30 degree ramp slides without friction and stays once its friction rises.
    static_cast<void>(world.addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(CollisionShape2D::Box{{1000.0F, 20.0F}}), .rotation = std::numbers::pi_v<float> / 6.0F}));
    const math::Vec2 start{15.25F, -26.41F};
    Body2D box = world.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Box{{40.0F, 40.0F}}), .material = {.friction = 0.0F}, .position = start, .rotation = std::numbers::pi_v<float> / 6.0F});
    simulate(0.5F);
    EXPECT_GT(math::Vec2::distance(start, box.getPosition()), 20.0F);

    box.setTransform(start, std::numbers::pi_v<float> / 6.0F);
    box.setLinearVelocity({});
    box.setAngularVelocity(0.0F);
    box.setMaterial({.density = 3.0F, .friction = 1.0F, .restitution = 0.2F});
    EXPECT_FLOAT_EQ(box.getMaterial().friction, 1.0F);
    EXPECT_FLOAT_EQ(box.getMaterial().restitution, 0.2F);
    EXPECT_FLOAT_EQ(box.getMaterial().density, 3.0F);
    EXPECT_NEAR(box.getMass(), 3.0F * 40.0F * 40.0F / (64.0F * 64.0F), 1e-3F);
    simulate(1.0F);
    EXPECT_LT(math::Vec2::distance(start, box.getPosition()), 2.0F);
    EXPECT_THROW(box.setMaterial({.friction = -1.0F}), std::invalid_argument);
    EXPECT_FLOAT_EQ(box.getMaterial().friction, 1.0F);

    box.setSleepVelocity(10.0F);
    EXPECT_NEAR(box.getSleepVelocity(), 10.0F, 1e-3F);
    box.setSleepEnabled(false);
    EXPECT_FALSE(box.isSleepEnabled());
}

TEST_F(BodyMotion2DTest, ListsItsContactsAndTheBodiesInsideSensors) {
    floor(100.0F);
    const Body2D crate = world.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Box{{40.0F, 40.0F}}), .position = {0.0F, 70.0F}});
    const Body2D zone = world.addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(CollisionShape2D::Box{{200.0F, 40.0F}}), .sensor = true, .position = {0.0F, 50.0F}});
    simulate(1.0F);
    const std::vector<ContactEvent2D> contacts = crate.getContacts();
    ASSERT_EQ(contacts.size(), 1U);
    EXPECT_EQ(contacts[0].first, crate);
    EXPECT_NEAR(contacts[0].normal.y, 1.0F, 1e-3F);
    EXPECT_GT(contacts[0].points[0].normalImpulse, 0.0F);
    EXPECT_FALSE(contacts[0].firstShape.has_value());
    EXPECT_FALSE(contacts[0].secondShape.has_value());
    const std::vector<Body2D> visitors = zone.getOverlaps();
    ASSERT_EQ(visitors.size(), 1U);
    EXPECT_EQ(visitors[0], crate);
    // A body without sensor parts holds nothing.
    EXPECT_TRUE(crate.getOverlaps().empty());
}

TEST_F(BodyMotion2DTest, OpenChainsCollideAlongEveryListedSegment) {
    // A ball thrown at the last segment of an open chain, which a chain whose end segments only guide their neighbors would leave without collision, bounces back.
    PhysicsWorld2D space({.gravity = {}}, backend);
    Body2D walls = space.addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(CollisionShape2D::Chain{.points = {{300.0F, 100.0F}, {100.0F, 100.0F}, {100.0F, -100.0F}}})});
    const Body2D ball = space.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Circle{8.0F}), .material = {.restitution = 1.0F}, .linearVelocity = {400.0F, 0.0F}});

    for (int step = 0; step < 60; ++step) {
        space.step(1.0F / 60.0F);
    }

    EXPECT_LT(ball.getPosition().x, 100.0F);
    const std::vector<Body2D::Outline> outlines = walls.getOutlines();
    ASSERT_EQ(outlines.size(), 1U);
    EXPECT_EQ(outlines.front().points.size(), 3U);
    EXPECT_FALSE(outlines.front().closed);
    EXPECT_THROW(static_cast<void>(CollisionShape2D::make(CollisionShape2D::Chain{.points = {{0.0F, 0.0F}}})), std::invalid_argument);

    // Taking the shape away takes the whole chain.
    walls.setShape(nullptr);
    EXPECT_TRUE(walls.getOutlines().empty());
}

} // namespace haylen::physics2d
