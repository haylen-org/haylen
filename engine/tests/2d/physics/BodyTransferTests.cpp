#include <gtest/gtest.h>

#include <memory>
#include <stdexcept>
#include <utility>
#include <vector>

#include "2d/physics/box2d/Backend2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"

namespace haylen::physics2d {

class BodyTransfer2DTest : public ::testing::Test {
  protected:
    static void simulate(PhysicsWorld2D& world, float seconds) {
        for (int step = 0; step < static_cast<int>(seconds * 60.0F); ++step) {
            world.step(1.0F / 60.0F);
        }
    }

    std::shared_ptr<box2d::Backend2D> backend = std::make_shared<box2d::Backend2D>();
    PhysicsWorld2D ground{{.gravity = {0.0F, 980.0F}}, backend};
    PhysicsWorld2D space{{.gravity = {0.0F, 0.0F}}, backend};
};

TEST_F(BodyTransfer2DTest, AMovedBodyKeepsItsStateAndObeysTheWorldItLandsIn) {
    const std::shared_ptr<const CollisionShape2D> circle = CollisionShape2D::make(CollisionShape2D::Circle{20.0F});
    Body2D ball = ground.addBody({.shape = circle, .material = {.density = 2.0F, .friction = 0.3F, .restitution = 0.8F}, .position = {100.0F, -50.0F}, .rotation = 0.5F, .linearVelocity = {300.0F, -120.0F}, .angularVelocity = 2.0F, .linearDamping = 0.25F, .angularDamping = 0.5F, .gravityScale = 1.5F, .bullet = true, .sleepVelocity = 3.0F});
    const float mass = ball.getMass();
    // The built-in backend holds a rotation as an approximate cosine and sine, so the moved body matches the rotation the body had, not the angle it was made with, within the error of that approximation.
    const float rotation = ball.getRotation();

    Body2D moved = ball.moveToWorld(space);
    EXPECT_FALSE(ball.isValid());
    ASSERT_TRUE(moved.isValid());
    EXPECT_EQ(moved.getWorld(), &space);
    EXPECT_EQ(ground.getStats().bodies, 0);
    EXPECT_NEAR(moved.getPosition().x, 100.0F, 1e-3F);
    EXPECT_NEAR(moved.getPosition().y, -50.0F, 1e-3F);
    EXPECT_NEAR(moved.getRotation(), rotation, 2e-3F);
    EXPECT_NEAR(moved.getLinearVelocity().x, 300.0F, 1e-2F);
    EXPECT_NEAR(moved.getLinearVelocity().y, -120.0F, 1e-2F);
    EXPECT_NEAR(moved.getAngularVelocity(), 2.0F, 1e-4F);
    EXPECT_FLOAT_EQ(moved.getLinearDamping(), 0.25F);
    EXPECT_FLOAT_EQ(moved.getAngularDamping(), 0.5F);
    EXPECT_FLOAT_EQ(moved.getGravityScale(), 1.5F);
    EXPECT_TRUE(moved.isBullet());
    EXPECT_NEAR(moved.getSleepVelocity(), 3.0F, 1e-3F);
    EXPECT_NEAR(moved.getMass(), mass, mass * 1e-4F);

    EXPECT_EQ(moved.getShape(), circle);
    EXPECT_FLOAT_EQ(moved.getMaterial().density, 2.0F);
    EXPECT_FLOAT_EQ(moved.getMaterial().friction, 0.3F);
    EXPECT_FLOAT_EQ(moved.getMaterial().restitution, 0.8F);

    // The world without gravity no longer pulls it down, so only the damping slows it.
    moved.setLinearDamping(0.0F);
    simulate(space, 1.0F);
    EXPECT_NEAR(moved.getLinearVelocity().y, -120.0F, 1.0F);
}

TEST_F(BodyTransfer2DTest, EveryKindOfShapeGoesAcrossWithItsMaterialFilterAndBehavior) {
    std::vector<CollisionShape2D::Child> children;
    children.push_back({.shape = CollisionShape2D::make(CollisionShape2D::Box{{80.0F, 40.0F}}), .rotation = 0.3F, .material = PhysicsMaterial2D{.tangentSpeed = 50.0F}, .filter = CollisionFilter2D{.category = 4, .mask = 6, .group = -2}});
    children.push_back({.shape = CollisionShape2D::make(CollisionShape2D::Capsule{{-30.0F, 30.0F}, {30.0F, 30.0F}, 10.0F}), .sensor = true});
    children.push_back({.shape = CollisionShape2D::make(CollisionShape2D::Segment{{-40.0F, -40.0F}, {40.0F, -40.0F}}), .material = PhysicsMaterial2D{.oneWay = math::Vec2{0.0F, -1.0F}}});
    children.push_back({.shape = CollisionShape2D::make(CollisionShape2D::Polygon{.points = {{0.0F, 0.0F}, {60.0F, 0.0F}, {60.0F, 60.0F}, {30.0F, 20.0F}, {0.0F, 60.0F}}})});
    children.push_back({.shape = CollisionShape2D::make(CollisionShape2D::Chain{.points = {{-100.0F, 100.0F}, {0.0F, 120.0F}, {100.0F, 100.0F}}}), .material = PhysicsMaterial2D{.friction = 0.9F}});
    children.push_back({.shape = CollisionShape2D::make(CollisionShape2D::Chain{.points = {{-50.0F, 200.0F}, {50.0F, 200.0F}, {50.0F, 260.0F}, {-50.0F, 260.0F}}, .loop = true}), .material = PhysicsMaterial2D{.rollingResistance = 0.2F}});
    const std::shared_ptr<const CollisionShape2D> shape = CollisionShape2D::make(CollisionShape2D::Compound{std::move(children)});
    const Body2D::Events events{.contact = false, .hit = false, .sensor = true};
    Body2D crate = ground.addBody({.type = Body2D::Type::Kinematic, .shape = shape, .material = {.density = 2.0F, .restitution = 0.4F}, .filter = {.category = 2}, .events = events, .position = {0.0F, 0.0F}});
    const std::vector<Body2D::Outline> before = crate.getOutlines();

    Body2D moved = crate.moveToWorld(space);
    EXPECT_EQ(moved.getType(), Body2D::Type::Kinematic);
    EXPECT_EQ(moved.getShape(), shape);
    EXPECT_EQ(moved.getChildCount(), 6U);
    EXPECT_FLOAT_EQ(moved.getMaterial().density, 2.0F);
    EXPECT_FLOAT_EQ(moved.getMaterial().restitution, 0.4F);
    EXPECT_EQ(moved.getFilter().category, 2U);
    EXPECT_FALSE(moved.isSensor());
    EXPECT_EQ(moved.getEvents(), events);

    // The outlines of the parts, the chains joined as before, land where they were.
    const std::vector<Body2D::Outline> after = moved.getOutlines();
    ASSERT_EQ(after.size(), before.size());

    for (std::size_t index = 0; index < before.size(); ++index) {
        ASSERT_EQ(after[index].points.size(), before[index].points.size()) << "Outline " << index;
        EXPECT_EQ(after[index].closed, before[index].closed) << "Outline " << index;

        for (std::size_t point = 0; point < before[index].points.size(); ++point) {
            EXPECT_NEAR(math::Vec2::distance(after[index].points[point], before[index].points[point]), 0.0F, 1e-2F) << "Outline " << index << ", point " << point;
        }
    }
}

TEST_F(BodyTransfer2DTest, KeepsSizeSpeedAndHandSetMassInAWorldOfAnotherScale) {
    PhysicsWorld2D fine({.gravity = {}, .pixelsPerMeter = 16.0F}, backend);
    Body2D block = ground.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Box{{64.0F, 32.0F}}), .linearVelocity = {200.0F, 0.0F}});
    block.setMassData({.mass = 5.0F, .center = {10.0F, 0.0F}, .inertia = 9000.0F});

    Body2D moved = block.moveToWorld(fine);
    const std::vector<Body2D::Outline> outlines = moved.getOutlines();
    ASSERT_EQ(outlines.size(), 1U);
    ASSERT_EQ(outlines[0].points.size(), 4U);
    EXPECT_NEAR(outlines[0].points[0].x, -32.0F, 1e-3F);
    EXPECT_NEAR(outlines[0].points[0].y, -16.0F, 1e-3F);
    EXPECT_NEAR(moved.getLinearVelocity().x, 200.0F, 1e-2F);
    EXPECT_NEAR(moved.getMass(), 5.0F, 1e-4F);
    EXPECT_NEAR(moved.getCenterOfMass().x, 10.0F, 1e-3F);
    EXPECT_NEAR(moved.getInertia(), 9000.0F, 1.0F);

    simulate(fine, 1.0F);
    EXPECT_NEAR(moved.getPosition().x, 200.0F, 1.0F);
}

TEST_F(BodyTransfer2DTest, JointsEndAndTheSameWorldIsRefused) {
    const Body2D anchor = ground.addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(CollisionShape2D::Box{{10.0F, 10.0F}})});
    Body2D swing = ground.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Circle{10.0F}), .position = {50.0F, 0.0F}});
    const Joint2D joint = ground.addJoint(Joint2D::Type::Hinge, anchor, swing, {.point = {0.0F, 0.0F}});

    EXPECT_THROW(static_cast<void>(swing.moveToWorld(ground)), std::invalid_argument);
    EXPECT_TRUE(swing.isValid());

    const Body2D moved = swing.moveToWorld(space);
    EXPECT_FALSE(joint.isValid());
    EXPECT_TRUE(anchor.isValid());
    EXPECT_EQ(moved.getWorld(), &space);
    EXPECT_THROW(static_cast<void>(swing.moveToWorld(space)), std::logic_error);
}

} // namespace haylen::physics2d
