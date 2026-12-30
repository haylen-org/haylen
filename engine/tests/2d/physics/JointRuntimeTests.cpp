#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <stdexcept>
#include <tuple>

#include "2d/physics/box2d/Backend2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::physics2d {

class JointRuntime2DTest : public ::testing::Test {
  protected:
    void simulate(float seconds) {
        run(world, seconds);
    }

    static void run(PhysicsWorld2D& space, float seconds) {
        for (int step = 0; step < static_cast<int>(seconds * 60.0F); ++step) {
            space.step(1.0F / 60.0F);
        }
    }

    Body2D box(math::Vec2 position, float density = 1.0F) {
        return world.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Box{{20.0F, 20.0F}}), .material = {.density = density}, .position = position});
    }

    std::shared_ptr<box2d::Backend2D> backend = std::make_shared<box2d::Backend2D>();
    PhysicsWorld2D world{{}, backend};
};

TEST_F(JointRuntime2DTest, HingesReportTheirAngleAndChangeWhileRunning) {
    PhysicsWorld2D space({.gravity = {}}, backend);
    const Body2D pin = space.addBody({.type = Body2D::Type::Static});
    Body2D lever = space.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Box{{100.0F, 10.0F}}), .position = {50.0F, 0.0F}});
    const Joint2D::Motor spring{.state = Joint2D::MotorState::Position, .spring = {.frequency = 4.0F, .damping = 0.7F}};
    Joint2D hinge = space.addJoint(Joint2D::Type::Hinge, pin, lever, {.motor = spring});
    EXPECT_EQ(hinge.getType(), Joint2D::Type::Hinge);
    EXPECT_EQ(hinge.getFirst(), pin);
    EXPECT_EQ(hinge.getSecond(), lever);
    run(space, 2.0F);
    EXPECT_NEAR(hinge.getAngle(), 0.0F, 0.05F);

    // The motor of position pulls the lever to a new target, and limits stop it short of the target.
    hinge.setMotor({.state = Joint2D::MotorState::Position, .targetPosition = 0.8F, .spring = {.frequency = 4.0F, .damping = 0.7F}});
    EXPECT_FLOAT_EQ(hinge.getMotor().targetPosition, 0.8F);
    run(space, 3.0F);
    EXPECT_NEAR(hinge.getAngle(), 0.8F, 0.05F);
    EXPECT_NEAR(hinge.getAngle(), lever.getRotation(), 1e-3F);
    hinge.setLimits(-0.2F, 0.3F);
    EXPECT_FLOAT_EQ(hinge.getLower(), -0.2F);
    EXPECT_FLOAT_EQ(hinge.getUpper(), 0.3F);
    run(space, 2.0F);
    EXPECT_LT(hinge.getAngle(), 0.32F);

    hinge.setMotor({.state = Joint2D::MotorState::Velocity, .maxTorque = 1000.0F});
    const Joint2D::Motor motor = hinge.getMotor();
    EXPECT_EQ(motor.state, Joint2D::MotorState::Velocity);
    EXPECT_NEAR(motor.maxTorque, 1000.0F, 0.1F);
    EXPECT_THROW(hinge.setLimits(1.0F, 0.0F), std::invalid_argument);
    EXPECT_THROW(hinge.setLimits(-4.0F, 0.0F), std::invalid_argument);
    EXPECT_THROW(hinge.setMotor({.maxTorque = -1.0F}), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(hinge.getLength()), std::logic_error);
    EXPECT_THROW(static_cast<void>(hinge.getTarget()), std::logic_error);
    EXPECT_THROW(static_cast<void>(hinge.getSpring()), std::logic_error);
}

// The friction of a hinge and of a slider works beside the spring of their motor: a spring weaker than it leaves the lever where it was put, and a stronger one brings it back.
TEST_F(JointRuntime2DTest, FrictionHoldsAJointBesideItsSpring) {
    PhysicsWorld2D space({.gravity = {}}, backend);
    for (const Joint2D::Type type : {Joint2D::Type::Hinge, Joint2D::Type::Slider}) {
        const Joint2D::Motor spring{.state = Joint2D::MotorState::Position, .spring = {.frequency = 1.0F, .damping = 1.0F}};
        const math::Vec2 place{0.0F, type == Joint2D::Type::Hinge ? 0.0F : 500.0F};
        Body2D lever = space.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Box{{64.0F, 64.0F}}), .position = place, .sleepEnabled = false});
        Joint2D joint = space.addJoint(type, lever, std::nullopt, {.point = place, .motor = spring, .friction = 1.0e6F});
        const auto reached = [&] { return type == Joint2D::Type::Hinge ? joint.getAngle() : joint.getPosition(); };
        // clang-format off
        const auto push = [&] {
            joint.setEnabled(false);
            lever.setPosition(type == Joint2D::Type::Hinge ? place : place + math::Vec2{50.0F, 0.0F});
            lever.setRotation(type == Joint2D::Type::Hinge ? 0.5F : 0.0F);
            joint.setEnabled(true);
        };
        // clang-format on
        push();
        const float away = reached();
        EXPECT_GT(std::abs(away), 0.4F);
        run(space, 1.0F);
        EXPECT_NEAR(reached(), away, 0.02F * std::abs(away));
        EXPECT_FLOAT_EQ(joint.getFriction(), 1.0e6F);
        EXPECT_EQ(joint.getMotor(), spring);

        joint.setMotor({.state = Joint2D::MotorState::Velocity, .targetVelocity = 1.0F, .maxForce = 2.0e6F, .maxTorque = 2.0e6F});
        EXPECT_EQ(joint.getMotor().state, Joint2D::MotorState::Velocity);
        EXPECT_FLOAT_EQ(joint.getMotor().targetVelocity, 1.0F);
        joint.setMotor(spring);
        EXPECT_FLOAT_EQ(joint.getFriction(), 1.0e6F);

        joint.setFriction(0.0F);
        push();
        run(space, 3.0F);
        EXPECT_NEAR(reached(), 0.0F, 0.02F * std::abs(away));
        EXPECT_THROW(joint.setFriction(-1.0F), std::invalid_argument);
        lever.remove();
    }

    const Body2D wheel = space.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Circle{10.0F})});
    EXPECT_THROW(space.addJoint(Joint2D::Type::Wheel, wheel, std::nullopt, {.friction = 1.0F}), std::invalid_argument);
}

TEST_F(JointRuntime2DTest, RopesToTheWorldSlackAndLimitTheirLength) {
    // A distance joint with limits is slack below its upper limit, which reeling in shortens, and a joint to the world holds its second point in the world.
    Body2D hero = box({0.0F, 100.0F});
    Joint2D rope = world.addJoint(Joint2D::Type::Distance, hero, std::nullopt, {.point = {0.0F, 100.0F}, .secondPoint = math::Vec2{}, .lower = 0.0F, .upper = 200.0F});
    EXPECT_EQ(rope.getFirst(), hero);
    EXPECT_FALSE(rope.getSecond().has_value());
    float farthest = 0.0F;
    for (int step = 0; step < 300; ++step) {
        world.step(1.0F / 60.0F);
        farthest = std::max(farthest, hero.getPosition().getLength());
    }

    EXPECT_NEAR(rope.getLength(), 200.0F, 2.0F);
    EXPECT_LT(farthest, 203.0F);
    EXPECT_NEAR(math::Vec2::distance(rope.getPoint(), hero.getPosition()), 0.0F, 0.01F);
    EXPECT_NEAR(math::Vec2::distance(rope.getSecondPoint(), {0.0F, 0.0F}), 0.0F, 0.01F);

    rope.setLimits(0.0F, 120.0F);
    simulate(2.0F);
    EXPECT_LT(rope.getLength(), 122.0F);
    rope.setRestLength(80.0F);
    EXPECT_NEAR(rope.getRestLength(), 80.0F, 1e-3F);
    EXPECT_THROW(rope.setRestLength(0.0F), std::invalid_argument);
    for (const float refused : {-5.0F, std::numeric_limits<float>::quiet_NaN()}) {
        EXPECT_THROW(static_cast<void>(world.addJoint(Joint2D::Type::Distance, hero, std::nullopt, {.secondPoint = math::Vec2{}, .restLength = refused})), std::invalid_argument);
    }

    EXPECT_THROW(static_cast<void>(world.addJoint(Joint2D::Type::Distance, hero, std::nullopt, {.lower = 0.0F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(world.addJoint(Joint2D::Type::Filter, hero, std::nullopt)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(world.addJoint(Joint2D::Type::Fixed, hero, hero)), std::invalid_argument);
}

TEST_F(JointRuntime2DTest, SliderLiftsCarryLoadsToTheirLimit) {
    // A lift whose motor force is twice the weight of itself and its load raises the load to the upper limit.
    Body2D lift = box({0.0F, 0.0F});
    Joint2D piston = world.addJoint(Joint2D::Type::Slider, lift, std::nullopt, {.axis = {0.0F, 1.0F}, .lower = -300.0F, .upper = 0.0F, .motor = {.state = Joint2D::MotorState::Velocity, .targetVelocity = -200.0F, .maxForce = 0.0F}});
    Body2D crate = box({0.0F, -21.0F});
    const float weight = (lift.getMass() + crate.getMass()) * 980.0F;
    piston.setMotor({.state = Joint2D::MotorState::Velocity, .targetVelocity = -200.0F, .maxForce = weight * 2.0F});
    EXPECT_NEAR(piston.getMotor().maxForce, weight * 2.0F, weight * 0.01F);
    simulate(3.0F);
    EXPECT_NEAR(piston.getPosition(), -300.0F, 1.0F);
    EXPECT_LT(crate.getPosition().y, -310.0F);
    piston.setMotor({.state = Joint2D::MotorState::Position, .targetPosition = -100.0F});
    EXPECT_NEAR(piston.getMotor().targetPosition, -100.0F, 1e-3F);
    EXPECT_EQ(piston.getMotor().state, Joint2D::MotorState::Position);
    EXPECT_THROW(static_cast<void>(world.addJoint(Joint2D::Type::Wheel, crate, std::nullopt, {.motor = {.state = Joint2D::MotorState::Position}})), std::invalid_argument);
    EXPECT_THROW(piston.setMotor({.state = Joint2D::MotorState::Position, .targetVelocity = 10.0F, .targetPosition = -100.0F}), std::invalid_argument);
}

TEST_F(JointRuntime2DTest, JointsBreakAboveTheirBreakForce) {
    // A fixed joint holds a box to the world under a break force of five times its weight, and lets go once the load passes it.
    Body2D shelf = box({0.0F, 0.0F});
    const float weight = shelf.getMass() * 980.0F;
    Joint2D glue = world.addJoint(Joint2D::Type::Fixed, shelf, std::nullopt, {.breakForce = weight * 5.0F});
    EXPECT_NEAR(glue.getBreakForce().value_or(0.0F), weight * 5.0F, weight * 0.01F);

    Joint2D endless = world.addJoint(Joint2D::Type::Fixed, shelf, std::nullopt, {.breakForce = std::numeric_limits<float>::infinity()});
    EXPECT_FALSE(endless.getBreakForce().has_value());
    endless.remove();
    simulate(2.0F);
    EXPECT_TRUE(glue.isValid());
    EXPECT_NEAR(glue.getLoad().force, weight, weight * 0.05F);

    Body2D anvil = box({0.0F, -100.0F}, 10.0F);
    std::size_t breaks = 0;
    for (int step = 0; step < 120 && breaks == 0; ++step) {
        world.step(1.0F / 60.0F);
        for (const PhysicsWorld2D::JointBreak& broken : world.getJointBreaks()) {
            EXPECT_EQ(broken.first, shelf);
            EXPECT_FALSE(broken.second.has_value());
            EXPECT_GT(broken.load.force, weight * 5.0F);
            ++breaks;
        }
    }

    EXPECT_EQ(breaks, 1U);
    EXPECT_FALSE(glue.isValid());
    EXPECT_THROW(static_cast<void>(world.addJoint(Joint2D::Type::Fixed, anvil, std::nullopt, {.breakTorque = -1.0F})), std::invalid_argument);
}

TEST_F(JointRuntime2DTest, MotorAndTargetJointsChangeWhileRunning) {
    Body2D puppet = box({100.0F, 0.0F});
    Joint2D motor = world.addJoint(Joint2D::Type::Motor, puppet, std::nullopt, {.motor = {.maxForce = 100000.0F, .maxTorque = 100000.0F}});
    EXPECT_NEAR(motor.getLinearOffset().x, 100.0F, 1e-3F);
    motor.setLinearOffset({0.0F, -100.0F});
    motor.setAngularOffset(0.5F);
    simulate(2.0F);
    EXPECT_NEAR(puppet.getPosition().y, -100.0F, 2.0F);
    EXPECT_NEAR(puppet.getRotation(), 0.5F, 0.05F);
    motor.setSpring({.frequency = 4.0F, .damping = 0.5F});
    EXPECT_EQ(motor.getSpring(), (Joint2D::Spring{.frequency = 4.0F, .damping = 0.5F}));

    Body2D crate = box({400.0F, 0.0F});
    Joint2D drag = world.addJoint(Joint2D::Type::Target, crate, std::nullopt, {.point = {400.0F, 0.0F}});
    drag.setMotor({.maxForce = crate.getMass() * 40000.0F});
    drag.setSpring({.frequency = 6.0F, .damping = 1.0F});
    drag.setTarget({400.0F, -200.0F});
    simulate(1.0F);
    EXPECT_NEAR(crate.getPosition().y, -200.0F, 5.0F);
    EXPECT_EQ(drag.getType(), Joint2D::Type::Target);
    EXPECT_EQ(motor.getType(), Joint2D::Type::Motor);
    EXPECT_NEAR(drag.getTarget().y, -200.0F, 1e-3F);
    drag.setConstraintSpring({.frequency = 30.0F, .damping = 1.0F});
    EXPECT_EQ(drag.getConstraintSpring(), (Joint2D::Spring{.frequency = 30.0F, .damping = 1.0F}));
    EXPECT_THROW(drag.setConstraintSpring({.frequency = 0.0F, .damping = 1.0F}), std::invalid_argument);
    EXPECT_THROW(drag.setMotor({.state = Joint2D::MotorState::Velocity}), std::invalid_argument);

    // A target joint between two bodies pulls the point of its first body toward its second point, which moves with the second body.
    Body2D load = box({600.0F, 0.0F});
    Joint2D tow = world.addJoint(Joint2D::Type::Target, load, crate, {.point = {600.0F, 0.0F}, .secondPoint = crate.getPosition()});
    EXPECT_EQ(tow.getFirst(), load);
    EXPECT_EQ(tow.getSecond(), crate);
    EXPECT_NEAR(tow.getPoint().x, 600.0F, 1e-3F);
    EXPECT_NEAR(tow.getTarget().x, crate.getPosition().x, 1e-3F);
    EXPECT_NEAR(tow.getTarget().y, crate.getPosition().y, 1e-3F);
    EXPECT_EQ(tow.getTarget(), tow.getSecondPoint());
}

TEST_F(JointRuntime2DTest, MotorsWithoutABoundStopAtTheLimits) {
    // A motor without a most force pushes with whatever it takes, and its joint still rests on the limit and leaves it at full speed once the motor turns around.
    PhysicsWorld2D space({.gravity = {}}, backend);
    const std::array<std::tuple<Joint2D::Type, Joint2D::Options, std::function<float(const Joint2D&)>>, 3> cases{{
        {Joint2D::Type::Slider, {.lower = -40.0F, .upper = 40.0F}, &Joint2D::getPosition},
        {Joint2D::Type::Hinge, {.lower = -1.0F, .upper = 1.0F}, &Joint2D::getAngle},
        {Joint2D::Type::Distance, {.secondPoint = math::Vec2{100.0F, 0.0F}, .lower = 60.0F, .upper = 140.0F}, &Joint2D::getLength},
    }};
    for (const auto& [type, options, read] : cases) {
        Body2D body = space.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Box{{20.0F, 20.0F}})});
        const float speed = (*options.upper - *options.lower) / 2.0F;
        Joint2D joint = space.addJoint(type, body, std::nullopt, options);
        joint.setMotor({.state = Joint2D::MotorState::Velocity, .targetVelocity = speed});
        run(space, 10.0F);
        EXPECT_NEAR(read(joint), *options.upper, speed * 0.001F);

        joint.setMotor({.state = Joint2D::MotorState::Velocity, .targetVelocity = -speed});
        run(space, 0.5F);
        EXPECT_NEAR(read(joint), *options.upper - speed * 0.5F, speed * 0.01F);

        // Limits that close in on the joint bring it back while the motor drives away from them, without a throw past the other one.
        joint.setMotor({.state = Joint2D::MotorState::Velocity, .targetVelocity = speed});
        run(space, 2.0F);
        joint.setLimits(*options.lower, *options.upper - speed * 0.5F);
        run(space, 0.05F);
        EXPECT_GT(read(joint), *options.upper - speed * 0.51F);
        run(space, 0.5F);
        EXPECT_NEAR(read(joint), *options.upper - speed * 0.5F, speed * 0.001F);
        body.remove();
    }
}

TEST_F(JointRuntime2DTest, EqualLimitsHoldADistanceJointAtTheirLength) {
    PhysicsWorld2D space({.gravity = {}}, backend);
    const Body2D body = space.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Box{{20.0F, 20.0F}})});
    const Joint2D joint = space.addJoint(Joint2D::Type::Distance, body, std::nullopt, {.secondPoint = math::Vec2{100.0F, 0.0F}, .lower = 60.0F, .upper = 60.0F});
    run(space, 1.0F);
    EXPECT_NEAR(joint.getLength(), 60.0F, 0.1F);
}

TEST_F(JointRuntime2DTest, RodsThatLoseTheirHoldLetTheirBodiesFall) {
    // A rigid rod and a springy one carry their boxes until limits make each of them a rope, and a rod whose motor drives without limits is a winch, which holds its length again once the motor is off.
    Body2D rod = box({0.0F, 100.0F});
    Joint2D rope = world.addJoint(Joint2D::Type::Distance, rod, std::nullopt, {.point = {0.0F, 100.0F}, .secondPoint = math::Vec2{0.0F, 0.0F}});
    Body2D bob = box({100.0F, 100.0F});
    Joint2D cord = world.addJoint(Joint2D::Type::Distance, bob, std::nullopt, {.point = {100.0F, 100.0F}, .secondPoint = math::Vec2{100.0F, 0.0F}, .spring = {.frequency = 4.0F, .damping = 1.0F}});
    Body2D cage = box({200.0F, 100.0F});
    Joint2D winch = world.addJoint(Joint2D::Type::Distance, cage, std::nullopt, {.point = {200.0F, 100.0F}, .secondPoint = math::Vec2{200.0F, 0.0F}, .motor = {.state = Joint2D::MotorState::Velocity, .targetVelocity = -20.0F}});
    simulate(2.0F);
    EXPECT_NEAR(rope.getLength(), 100.0F, 0.5F);
    EXPECT_NEAR(winch.getLength(), 60.0F, 0.5F);

    rope.setLimits(1.0F, 300.0F);
    cord.setLimits(1.0F, 300.0F);
    cord.setSpring({});
    winch.setMotor({});
    simulate(3.0F);
    EXPECT_NEAR(rope.getLength(), 300.0F, 1.0F);
    EXPECT_NEAR(cord.getLength(), 300.0F, 1.0F);
    EXPECT_NEAR(winch.getLength(), 100.0F, 0.5F);
}

TEST_F(JointRuntime2DTest, SpringsRestOnTheLimitBeforeTheirTarget) {
    // A stiff door told to open past its stop rests on the stop, keeps the angle it was told and opens on once the stop moves, and so do a piston and a spring.
    PhysicsWorld2D space({.gravity = {}}, backend);
    const Joint2D::Spring stiff{.frequency = 30.0F, .damping = 1.0F};
    const auto shape = CollisionShape2D::make(CollisionShape2D::Box{{20.0F, 20.0F}});
    Joint2D door = space.addJoint(Joint2D::Type::Hinge, space.addBody({.shape = shape}), std::nullopt, {.lower = 0.0F, .upper = 1.5F, .motor = {.state = Joint2D::MotorState::Position, .targetPosition = 2.0F, .spring = stiff}});
    Joint2D piston = space.addJoint(Joint2D::Type::Slider, space.addBody({.shape = shape, .position = {0.0F, 200.0F}}), std::nullopt, {.point = {0.0F, 200.0F}, .lower = -40.0F, .upper = 40.0F, .motor = {.state = Joint2D::MotorState::Position, .targetPosition = 400.0F, .spring = stiff}});
    Joint2D spring = space.addJoint(Joint2D::Type::Distance, space.addBody({.shape = shape, .position = {0.0F, 400.0F}}), std::nullopt, {.point = {0.0F, 400.0F}, .secondPoint = math::Vec2{100.0F, 400.0F}, .lower = 50.0F, .upper = 120.0F, .spring = stiff, .restLength = 300.0F});
    run(space, 5.0F);
    EXPECT_NEAR(door.getAngle(), 1.5F, 0.01F);
    EXPECT_FLOAT_EQ(door.getMotor().targetPosition, 2.0F);
    EXPECT_NEAR(piston.getPosition(), 40.0F, 0.1F);
    EXPECT_NEAR(spring.getLength(), 120.0F, 0.1F);
    EXPECT_NEAR(spring.getRestLength(), 300.0F, 1e-3F);

    door.setLimits(0.0F, 2.5F);
    piston.setLimits(-40.0F, 500.0F);
    spring.setLimits(50.0F, 400.0F);
    run(space, 5.0F);
    EXPECT_NEAR(door.getAngle(), 2.0F, 0.01F);
    EXPECT_NEAR(piston.getPosition(), 400.0F, 0.1F);
    EXPECT_NEAR(spring.getLength(), 300.0F, 0.1F);
}

TEST_F(JointRuntime2DTest, HingesTakeTheShortWayToAnyAngle) {
    // An angle beyond half a turn stands for the pose it names, whether the options or the motor of a running hinge give it.
    PhysicsWorld2D space({.gravity = {}}, backend);
    const Body2D needle = space.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Box{{100.0F, 10.0F}})});
    Joint2D hinge = space.addJoint(Joint2D::Type::Hinge, needle, std::nullopt, {.motor = {.state = Joint2D::MotorState::Position, .targetPosition = 4.0F}});
    run(space, 5.0F);
    EXPECT_NEAR(hinge.getAngle(), 4.0F - math::Math::kTau, 0.01F);
    hinge.setMotor({.state = Joint2D::MotorState::Position, .targetPosition = 10.0F});
    run(space, 5.0F);
    EXPECT_NEAR(hinge.getAngle(), 10.0F - 2.0F * math::Math::kTau, 0.01F);
}

// A joint that is off lets its body fall without a load or a break, and one that holds again starts without the load it had. The switch goes with a saved state.
TEST_F(JointRuntime2DTest, AJointLetsGoAndHoldsAgain) {
    const Body2D crate = box({0.0F, 40.0F});
    Joint2D hook = world.addJoint(Joint2D::Type::Distance, crate, std::nullopt, {.point = {0.0F, 40.0F}, .secondPoint = math::Vec2{0.0F, 0.0F}});
    Joint2D spare = world.addJoint(Joint2D::Type::Hinge, crate, std::nullopt, {.point = {0.0F, 40.0F}, .enabled = false, .breakForce = 0.0F});
    simulate(1.0F);
    EXPECT_NEAR(crate.getPosition().y, 40.0F, 0.5F);
    EXPECT_GT(hook.getLoad().force, 0.0F);
    ASSERT_TRUE(spare.isValid());
    EXPECT_FALSE(spare.isEnabled());

    PhysicsWorld2D::State hanging;
    world.save(hanging);
    hook.setEnabled(false);
    EXPECT_EQ(hook.getLoad().force, 0.0F);
    simulate(0.5F);
    EXPECT_GT(crate.getPosition().y, 100.0F);
    EXPECT_FALSE(hook.isEnabled());

    world.restore(hanging);
    EXPECT_TRUE(hook.isEnabled());
    hook.setEnabled(false);
    world.step(1.0F / 60.0F);
    hook.setEnabled(true);
    simulate(1.0F);
    EXPECT_NEAR(crate.getPosition().y, 40.0F, 0.5F);
}

// A filter joint keeps two bodies from colliding only while it is on.
TEST_F(JointRuntime2DTest, AFilterJointThatIsOffLetsItsBodiesCollide) {
    const Body2D floor = world.addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(CollisionShape2D::Box{{200.0F, 20.0F}}), .position = {0.0F, 60.0F}});
    const Body2D crate = box({0.0F, 0.0F});
    Joint2D apart = world.addJoint(Joint2D::Type::Filter, crate, floor, {.enabled = false});
    simulate(1.0F);
    EXPECT_NEAR(crate.getPosition().y, 40.0F, 1.0F);

    apart.setEnabled(true);
    simulate(1.0F);
    EXPECT_GT(crate.getPosition().y, 100.0F);
}

} // namespace haylen::physics2d
