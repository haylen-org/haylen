#include <gtest/gtest.h>

#include <cmath>
#include <stdexcept>

#include "2d/physics/box2d/Backend2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/World2D.hpp"

namespace haylen::physics2d {

class JointRuntimeTest : public ::testing::Test {
  protected:
    void simulate(float seconds) {
        for (int step = 0; step < static_cast<int>(seconds * 60.0F); ++step) {
            world.step(1.0F / 60.0F);
        }
    }

    Body2D box(math::Vec2 position, float density = 1.0F) {
        return world.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Box{{20.0F, 20.0F}}), .material = {.density = density}, .position = position});
    }

    box2d::Backend2D backend;
    World2D world{{}, backend};
    Body2D anchor = world.addBody({.type = Body2D::Type::Static});
};

TEST_F(JointRuntimeTest, RevoluteJointsReportTheirAngleAndChangeWhileRunning) {
    World2D space({.gravity = {}}, backend);
    const Body2D pin = space.addBody({.type = Body2D::Type::Static});
    Body2D lever = space.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Box{{100.0F, 10.0F}}), .position = {50.0F, 0.0F}});
    Joint2D hinge = space.addJoint(Joint2D::Type::Revolute, pin, lever, {.enableSpring = true, .hertz = 4.0F, .dampingRatio = 0.7F});
    EXPECT_EQ(hinge.getType(), Joint2D::Type::Revolute);
    EXPECT_EQ(hinge.getBodyA(), pin);
    EXPECT_EQ(hinge.getBodyB(), lever);
    // clang-format off
    const auto run = [&space](float seconds) {
        for (int step = 0; step < static_cast<int>(seconds * 60.0F); ++step) {
            space.step(1.0F / 60.0F);
        }
    };
    // clang-format on
    run(2.0F);
    EXPECT_NEAR(hinge.getAngle(), 0.0F, 0.05F);

    // The spring pulls the lever to a new target, and limits stop it short of the target.
    hinge.setTargetAngle(0.8F);
    EXPECT_FLOAT_EQ(hinge.getTargetAngle(), 0.8F);
    run(3.0F);
    EXPECT_NEAR(hinge.getAngle(), 0.8F, 0.05F);
    EXPECT_NEAR(hinge.getAngle(), lever.getRotation(), 1e-3F);
    hinge.setLimits(-0.2F, 0.3F);
    hinge.setLimitEnabled(true);
    EXPECT_TRUE(hinge.isLimitEnabled());
    EXPECT_FLOAT_EQ(hinge.getLower(), -0.2F);
    EXPECT_FLOAT_EQ(hinge.getUpper(), 0.3F);
    run(2.0F);
    EXPECT_LT(hinge.getAngle(), 0.32F);

    hinge.setHertz(2.0F);
    hinge.setDampingRatio(0.2F);
    EXPECT_FLOAT_EQ(hinge.getHertz(), 2.0F);
    EXPECT_FLOAT_EQ(hinge.getDampingRatio(), 0.2F);
    hinge.setMotorEnabled(true);
    hinge.setMaxMotorTorque(1000.0F);
    EXPECT_NEAR(hinge.getMaxMotorTorque(), 1000.0F, 0.1F);
    EXPECT_THROW(hinge.setLimits(1.0F, 0.0F), std::invalid_argument);
    EXPECT_THROW(hinge.setLimits(-4.0F, 0.0F), std::invalid_argument);
    EXPECT_THROW((void)hinge.getLength(), std::logic_error);
    EXPECT_THROW((void)hinge.getTarget(), std::logic_error);
}

TEST_F(JointRuntimeTest, RopeJointsSlackAndLimitTheirLength) {
    // A distance joint with a spring of no stiffness is slack below its maximum, which reeling in shortens.
    Body2D hero = box({0.0F, 100.0F});
    Joint2D rope = world.addJoint(Joint2D::Type::Distance, anchor, hero, {.anchorB = {0.0F, 100.0F}, .enableLimit = true, .lower = 0.0F, .upper = 200.0F, .enableSpring = true});
    float farthest = 0.0F;
    for (int step = 0; step < 300; ++step) {
        world.step(1.0F / 60.0F);
        farthest = std::max(farthest, hero.getPosition().getLength());
    }

    EXPECT_NEAR(rope.getCurrentLength(), 200.0F, 2.0F);
    EXPECT_LT(farthest, 203.0F);
    EXPECT_NEAR(math::Vec2::distance(rope.getAnchorA(), {0.0F, 0.0F}), 0.0F, 0.01F);
    EXPECT_NEAR(math::Vec2::distance(rope.getAnchorB(), hero.getPosition()), 0.0F, 0.01F);

    rope.setLimits(0.0F, 120.0F);
    simulate(2.0F);
    EXPECT_LT(rope.getCurrentLength(), 122.0F);
    rope.setLength(80.0F);
    EXPECT_NEAR(rope.getLength(), 80.0F, 1e-3F);
    EXPECT_THROW(rope.setLength(0.0F), std::invalid_argument);
}

TEST_F(JointRuntimeTest, PrismaticLiftsCarryLoadsToTheirLimit) {
    // A lift whose motor force is twice the weight of itself and its load raises the load to the upper limit.
    Body2D lift = box({0.0F, 0.0F});
    Joint2D piston = world.addJoint(Joint2D::Type::Prismatic, anchor, lift, {.enableLimit = true, .lower = -300.0F, .upper = 0.0F, .enableMotor = true, .motorSpeed = -200.0F, .axis = {0.0F, 1.0F}});
    Body2D crate = box({0.0F, -21.0F});
    const float weight = (lift.getMass() + crate.getMass()) * 980.0F;
    piston.setMaxMotorForce(weight * 2.0F);
    EXPECT_NEAR(piston.getMaxMotorForce(), weight * 2.0F, weight * 0.01F);
    simulate(3.0F);
    EXPECT_NEAR(piston.getTranslation(), -300.0F, 1.0F);
    EXPECT_LT(crate.getPosition().y, -310.0F);
    piston.setTargetTranslation(-100.0F);
    EXPECT_NEAR(piston.getTargetTranslation(), -100.0F, 1e-3F);
}

TEST_F(JointRuntimeTest, JointsBreakAboveTheirBreakForce) {
    // A weld holds a box under a break force of five times its weight, and lets go once the load passes it.
    Body2D shelf = box({0.0F, 0.0F});
    const float weight = shelf.getMass() * 980.0F;
    Joint2D weld = world.addJoint(Joint2D::Type::Weld, anchor, shelf, {.breakForce = weight * 5.0F});
    EXPECT_NEAR(weld.getBreakForce().value_or(0.0F), weight * 5.0F, weight * 0.01F);
    simulate(2.0F);
    EXPECT_TRUE(weld.isValid());
    EXPECT_NEAR(weld.getConstraintForce().getLength(), weight, weight * 0.05F);

    Body2D anvil = box({0.0F, -100.0F}, 10.0F);
    std::size_t breaks = 0;
    for (int step = 0; step < 120 && breaks == 0; ++step) {
        world.step(1.0F / 60.0F);
        breaks += world.getJointBreaks().size();
    }

    EXPECT_EQ(breaks, 1U);
    EXPECT_FALSE(weld.isValid());
    EXPECT_GT(anvil.getMass(), 0.0F);
    EXPECT_THROW((void)world.addJoint(Joint2D::Type::Weld, anchor, anvil, {.breakTorque = -1.0F}), std::invalid_argument);
}

TEST_F(JointRuntimeTest, MotorAndMouseJointsChangeWhileRunning) {
    Body2D puppet = box({100.0F, 0.0F});
    Joint2D motor = world.addJoint(Joint2D::Type::Motor, anchor, puppet, {.maxMotorForce = 100000.0F, .maxMotorTorque = 100000.0F});
    EXPECT_NEAR(motor.getLinearOffset().x, 100.0F, 1e-3F);
    motor.setLinearOffset({0.0F, -100.0F});
    motor.setAngularOffset(0.5F);
    simulate(2.0F);
    EXPECT_NEAR(puppet.getPosition().y, -100.0F, 2.0F);
    EXPECT_NEAR(puppet.getRotation(), 0.5F, 0.05F);
    EXPECT_TRUE(motor.isSpringEnabled());
    motor.setHertz(4.0F);
    motor.setDampingRatio(0.5F);
    EXPECT_FLOAT_EQ(motor.getHertz(), 4.0F);
    EXPECT_FLOAT_EQ(motor.getDampingRatio(), 0.5F);

    Body2D crate = box({400.0F, 0.0F});
    Joint2D drag = world.addJoint(Joint2D::Type::Mouse, anchor, crate, {.anchorB = {400.0F, 0.0F}});
    drag.setMaxMotorForce(crate.getMass() * 40000.0F);
    drag.setHertz(6.0F);
    drag.setTarget({400.0F, -200.0F});
    simulate(1.0F);
    EXPECT_NEAR(crate.getPosition().y, -200.0F, 5.0F);
    EXPECT_EQ(drag.getType(), Joint2D::Type::Mouse);
    EXPECT_EQ(motor.getType(), Joint2D::Type::Motor);
    EXPECT_NEAR(drag.getTarget().y, -200.0F, 1e-3F);
    drag.setConstraintHertz(30.0F);
    drag.setConstraintDampingRatio(1.0F);
    EXPECT_FLOAT_EQ(drag.getConstraintHertz(), 30.0F);
    EXPECT_FLOAT_EQ(drag.getConstraintDampingRatio(), 1.0F);
    EXPECT_THROW(drag.setConstraintHertz(0.0F), std::invalid_argument);
}

} // namespace haylen::physics2d
