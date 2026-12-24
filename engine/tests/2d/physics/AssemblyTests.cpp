#include <gtest/gtest.h>

#include <algorithm>
#include <memory>
#include <numbers>
#include <stdexcept>
#include <vector>

#include "2d/physics/box2d/Backend2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/Grabber2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/2d/physics/Ragdoll2D.hpp"
#include "haylen/2d/physics/Rope2D.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::physics2d {

class Assembly2DTest : public ::testing::Test {
  protected:
    void simulate(float seconds) {
        for (int step = 0; step < static_cast<int>(seconds * 60.0F); ++step) {
            world.step(1.0F / 60.0F);
        }
    }

    Body2D ground(math::Vec2 center, math::Vec2 size) {
        return world.addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(CollisionShape2D::Box{size}), .position = center});
    }

    box2d::Backend2D backend;
    PhysicsWorld2D world{{}, backend};
};

TEST_F(Assembly2DTest, RopesChainTheirSegmentsAndHang) {
    Body2D hook = world.addBody({.type = Body2D::Type::Static, .position = {0.0F, 0.0F}});
    Rope2D rope = Rope2D::create(world, {.start = {0.0F, 0.0F}, .end = {200.0F, 0.0F}, .segments = 10, .linearDamping = 1.0F, .startBody = hook});
    EXPECT_EQ(rope.getBodies().size(), 10U);
    // Nine joints between segments, one to the hook and the slack joint that limits the length.
    EXPECT_EQ(rope.getJoints().size(), 11U);
    EXPECT_FLOAT_EQ(rope.getSegmentLength(), 20.0F);
    EXPECT_EQ(rope.getPoints().size(), 11U);
    EXPECT_NEAR(rope.getPoints().back().x, 200.0F, 1e-3F);

    // The free end swings down below the hook while the first point stays on it.
    simulate(6.0F);
    const std::vector<math::Vec2> points = rope.getPoints();
    EXPECT_NEAR(math::Vec2::distance(points.front(), {0.0F, 0.0F}), 0.0F, 1.5F);
    EXPECT_GT(points.back().y, 150.0F);
    EXPECT_EQ(rope.getSegments().size(), 10U);
    EXPECT_FLOAT_EQ(rope.getSegments().front().length, 20.0F);

    rope.destroy();
    EXPECT_FALSE(rope.isValid());
    EXPECT_EQ(world.getBodyCount(), 1U);
    EXPECT_THROW(static_cast<void>(Rope2D::create(world, {.segments = 0})), std::invalid_argument);

    // A rope that fails halfway leaves no bodies behind.
    PhysicsWorld2D other{{}, backend};
    const Body2D stranger = other.addBody();
    EXPECT_THROW(static_cast<void>(Rope2D::create(world, {.start = {0.0F, 0.0F}, .end = {100.0F, 0.0F}, .segments = 4, .endBody = stranger})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Rope2D::create(world, {.start = {0.0F, 0.0F}, .end = {100.0F, 0.0F}, .density = -1.0F, .pinStart = true})), std::invalid_argument);
    EXPECT_EQ(world.getBodyCount(), 1U);
}

TEST_F(Assembly2DTest, BridgesHoldLoadsBetweenPinnedEnds) {
    Rope2D bridge = Rope2D::createBridge(world, {.start = {0.0F, 100.0F}, .end = {300.0F, 100.0F}, .segments = 12, .thickness = 8.0F});
    // Eleven joints between planks and one at each end, which the world holds, so the bridge needs no length limit.
    EXPECT_EQ(bridge.getJoints().size(), 13U);
    EXPECT_EQ(world.getBodyCount(), 12U);

    Body2D crate = world.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Box{{30.0F, 30.0F}}), .position = {150.0F, 60.0F}});
    simulate(3.0F);
    // The bridge sags under the crate without letting it fall through.
    EXPECT_GT(crate.getPosition().y, 60.0F);
    EXPECT_LT(crate.getPosition().y, 200.0F);

    bridge.destroy();
    EXPECT_EQ(world.getBodyCount(), 1U);
}

TEST_F(Assembly2DTest, RagdollsFallAsOneFigure) {
    ground({0.0F, 300.0F}, {1000.0F, 20.0F});
    Ragdoll2D ragdoll = Ragdoll2D::create(world, {.position = {0.0F, 100.0F}, .height = 128.0F, .stiffness = 0.3F});
    EXPECT_EQ(ragdoll.getBodies().size(), Ragdoll2D::kPartCount);
    EXPECT_EQ(ragdoll.getJoints().size(), Ragdoll2D::kPartCount - 1);
    EXPECT_LT(ragdoll.getBody(Ragdoll2D::Part::Head).getPosition().y, ragdoll.getBody(Ragdoll2D::Part::LowerLegLeft).getPosition().y);

    simulate(4.0F);
    // Everything rests on the ground, and the joints keep the head near the chest.
    for (const Body2D& part : ragdoll.getBodies()) {
        EXPECT_LT(part.getPosition().y, 295.0F);
        EXPECT_GT(part.getPosition().y, 150.0F);
    }

    EXPECT_LT(math::Vec2::distance(ragdoll.getBody(Ragdoll2D::Part::Head).getPosition(), ragdoll.getBody(Ragdoll2D::Part::Chest).getPosition()), 64.0F);

    EXPECT_EQ(core::EnumNames<Ragdoll2D::Part>::fromName("lowerLegRight"), Ragdoll2D::Part::LowerLegRight);
    EXPECT_EQ(core::EnumNames<Ragdoll2D::Part>::name(Ragdoll2D::Part::Chest), "chest");
    EXPECT_FALSE(core::EnumNames<Ragdoll2D::Part>::fromName("tail").has_value());
    ragdoll.destroy();
    EXPECT_FALSE(ragdoll.isValid());
    EXPECT_THROW(static_cast<void>(Ragdoll2D::create(world, {.filter = {.group = 1}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Ragdoll2D::create(world, {.stiffness = 2.0F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Ragdoll2D::create(world, {.density = -1.0F})), std::invalid_argument);
    EXPECT_EQ(world.getBodyCount(), 1U);
}

TEST_F(Assembly2DTest, OneWayPlatformsLetBodiesUpFromBelow) {
    Body2D platform = world.addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(CollisionShape2D::Box{{200.0F, 10.0F}}), .material = {.oneWay = math::Vec2{0.0F, -1.0F}}, .position = {0.0F, 0.0F}});
    EXPECT_EQ(platform.getMaterial().oneWay, math::Vec2(0.0F, -1.0F));

    // A ball thrown up from below passes through, then lands on top.
    const std::shared_ptr<const CollisionShape2D> circle = CollisionShape2D::make(CollisionShape2D::Circle{8.0F});
    Body2D ball = world.addBody({.shape = circle, .position = {0.0F, 60.0F}, .linearVelocity = {0.0F, -700.0F}});
    simulate(2.5F);
    EXPECT_LT(ball.getPosition().y, -5.0F);
    EXPECT_NEAR(ball.getLinearVelocity().y, 0.0F, 1.0F);

    // A solid platform stops the same throw from below.
    platform.setMaterial({});
    EXPECT_FALSE(platform.getMaterial().oneWay.has_value());
    Body2D blocked = world.addBody({.shape = circle, .position = {60.0F, 60.0F}, .linearVelocity = {0.0F, -700.0F}});
    simulate(2.0F);
    EXPECT_GT(blocked.getPosition().y, 5.0F);
    EXPECT_THROW(platform.setMaterial({.oneWay = math::Vec2{}}), std::invalid_argument);
}

TEST_F(Assembly2DTest, OneWayDirectionsTurnWithTheirBody) {
    // Upside down, a platform that points up lets bodies fall through from above and stops them from below.
    static_cast<void>(world.addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(CollisionShape2D::Box{{200.0F, 10.0F}}), .material = {.oneWay = math::Vec2{0.0F, -1.0F}}, .position = {0.0F, 0.0F}, .rotation = std::numbers::pi_v<float>}));
    const std::shared_ptr<const CollisionShape2D> circle = CollisionShape2D::make(CollisionShape2D::Circle{8.0F});
    const Body2D falling = world.addBody({.shape = circle, .position = {-50.0F, -60.0F}});
    const Body2D thrown = world.addBody({.shape = circle, .position = {50.0F, 60.0F}, .linearVelocity = {0.0F, -700.0F}});
    simulate(1.0F);
    EXPECT_GT(falling.getPosition().y, 20.0F);
    EXPECT_GT(thrown.getPosition().y, 5.0F);
}

TEST_F(Assembly2DTest, ConveyorsCarryBodiesAlongTheirSurface) {
    Body2D belt = world.addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(CollisionShape2D::Box{{2000.0F, 10.0F}}), .material = {.friction = 0.8F, .tangentSpeed = 120.0F}, .position = {0.0F, 0.0F}});
    EXPECT_NEAR(belt.getMaterial().tangentSpeed, 120.0F, 1e-3F);

    const Body2D crate = world.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Box{{20.0F, 20.0F}}), .position = {0.0F, -20.0F}});
    simulate(2.0F);
    EXPECT_GT(crate.getPosition().x, 100.0F);
    EXPECT_NEAR(crate.getLinearVelocity().x, 120.0F, 10.0F);

    belt.setMaterial({.friction = 0.8F, .tangentSpeed = -120.0F});
    simulate(2.0F);
    EXPECT_LT(crate.getLinearVelocity().x, -100.0F);
}

TEST_F(Assembly2DTest, MaterialsReachBodiesAtRest) {
    // A crate that rests on a still belt starts moving once the belt runs, and slides down a ramp once the ramp turns to ice, although nothing moved between them.
    const std::shared_ptr<const CollisionShape2D> box = CollisionShape2D::make(CollisionShape2D::Box{{20.0F, 20.0F}});
    Body2D belt = world.addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(CollisionShape2D::Box{{2000.0F, 10.0F}}), .material = {.friction = 0.8F}, .position = {0.0F, 0.0F}});
    const Body2D crate = world.addBody({.shape = box, .position = {0.0F, -20.0F}, .sleepEnabled = false});

    Body2D ramp = world.addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(CollisionShape2D::Box{{400.0F, 10.0F}}), .material = {.friction = 1.0F}, .position = {0.0F, 400.0F}, .rotation = 0.3F});
    Body2D block = world.addBody({.shape = box, .material = {.friction = 1.0F}, .position = {6.0F, 380.0F}, .rotation = 0.3F, .sleepEnabled = false});
    simulate(1.0F);
    EXPECT_NEAR(crate.getLinearVelocity().x, 0.0F, 1.0F);
    EXPECT_LT(block.getLinearVelocity().getLength(), 1.0F);

    belt.setMaterial({.friction = 0.8F, .tangentSpeed = 120.0F});
    ramp.setMaterial({.friction = 0.0F});
    block.setMaterial({.friction = 0.0F});
    simulate(1.0F);
    EXPECT_NEAR(crate.getLinearVelocity().x, 120.0F, 10.0F);
    EXPECT_GT(block.getLinearVelocity().getLength(), 100.0F);
}

TEST_F(Assembly2DTest, RopesWithALengthLimitHoldHeavyLoads) {
    // A load a hundred times the mass of a segment stretches a plain chain, and the length limit holds it at the length of the rope.
    for (const bool limited : {false, true}) {
        PhysicsWorld2D chain{{}, backend};
        const Body2D load = chain.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Circle{20.0F}), .material = {.density = 40.0F}, .position = {0.0F, 400.0F}});
        const Rope2D rope = Rope2D::create(chain, {.start = {0.0F, 0.0F}, .end = {0.0F, 380.0F}, .segments = 20, .pinStart = true, .limitLength = limited, .endBody = load});

        for (int step = 0; step < 300; ++step) {
            chain.step(1.0F / 60.0F);
        }

        const float stretch = load.getPosition().y - 400.0F;
        if (limited) {
            EXPECT_LT(stretch, 4.0F);
        } else {
            EXPECT_GT(stretch, 8.0F);
        }
    }
}

TEST_F(Assembly2DTest, CutRopesFallApart) {
    // The length limit of a rope goes with the first link that is cut, broken or lost with its segment, so the loose pieces fall instead of hanging in the air at the length of the rope.
    ground({0.0F, 700.0F}, {2000.0F, 40.0F});
    const Body2D lamp = world.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Circle{20.0F}), .position = {300.0F, 300.0F}});
    const Rope2D loose = Rope2D::create(world, {.start = {0.0F, 0.0F}, .end = {0.0F, 300.0F}, .segments = 16, .pinStart = true});
    const Rope2D hanging = Rope2D::create(world, {.start = {300.0F, 0.0F}, .end = {300.0F, 300.0F}, .segments = 16, .pinStart = true, .endBody = lamp});
    Rope2D torn = Rope2D::create(world, {.start = {600.0F, 0.0F}, .end = {600.0F, 300.0F}, .segments = 16, .pinStart = true});
    simulate(2.0F);
    ASSERT_EQ(loose.getJoints().size(), 17U);
    ASSERT_TRUE(loose.getJoints().back().isValid());

    Joint2D(loose.getJoints()[8]).destroy();
    Joint2D(hanging.getJoints()[8]).setBreakForce(0.0F);
    Body2D(torn.getBodies()[8]).destroy();
    simulate(2.0F);

    EXPECT_FALSE(loose.getJoints().back().isValid());
    EXPECT_FALSE(hanging.getJoints().back().isValid());
    EXPECT_FALSE(torn.getJoints().back().isValid());
    EXPECT_GT(loose.getBodies().back().getPosition().y, 600.0F);
    EXPECT_GT(lamp.getPosition().y, 600.0F);
    EXPECT_GT(torn.getBodies().back().getPosition().y, 600.0F);
    EXPECT_LT(loose.getBodies().front().getPosition().y, 160.0F);
}

TEST_F(Assembly2DTest, RagdollsComputeJointStiffnessFromTheirSize) {
    // A stiff figure of any size and scale bends its joints with torques that grow with its weight, and a limp one keeps none.
    const Ragdoll2D small = Ragdoll2D::create(world, {.height = 100.0F, .stiffness = 0.5F});
    const Ragdoll2D tall = Ragdoll2D::create(world, {.position = {400.0F, 0.0F}, .height = 200.0F, .stiffness = 0.5F, .filter = {.group = -2}});
    const Ragdoll2D limp = Ragdoll2D::create(world, {.position = {800.0F, 0.0F}, .stiffness = 0.0F, .filter = {.group = -3}});
    const float smallTorque = small.getJoints()[1].getMotor().maxTorque;
    const float tallTorque = tall.getJoints()[1].getMotor().maxTorque;
    EXPECT_GT(smallTorque, 0.0F);
    // Mass grows with the area and the lever with the height, so the torque grows eight times when the height doubles.
    EXPECT_NEAR(tallTorque / smallTorque, 8.0F, 0.1F);
    EXPECT_EQ(limp.getJoints()[1].getMotor().state, Joint2D::MotorState::Off);
    EXPECT_NEAR(small.getMass() * 4.0F, tall.getMass(), tall.getMass() * 0.01F);
}

TEST_F(Assembly2DTest, GrabbersDragRagdollsOverSteps) {
    // A ragdoll lying in front of a step follows a drag by one hand up onto the step and over it, as a figure dragged up stairs does.
    ground({0.0F, 300.0F}, {2000.0F, 40.0F});
    ground({300.0F, 220.0F}, {300.0F, 120.0F});
    Ragdoll2D ragdoll = Ragdoll2D::create(world, {.position = {0.0F, 200.0F}, .height = 160.0F});
    simulate(2.0F);

    Grabber2D grabber(world, {.pickRadius = 12.0F});
    const Body2D hand = ragdoll.getBody(Ragdoll2D::Part::LowerArmRight);
    ASSERT_TRUE(grabber.grab(hand.getPosition()).has_value());
    EXPECT_GT(grabber.getForce(), 0.0F);

    for (int step = 0; step < 240; ++step) {
        const float progress = std::min(1.0F, static_cast<float>(step) / 120.0F);
        grabber.moveTo(math::Vec2::lerp(hand.getPosition(), {320.0F, 0.0F}, progress));
        world.step(1.0F / 60.0F);
    }

    grabber.release();
    simulate(2.0F);

    // The whole figure lies on top of the step.
    for (const Body2D& part : ragdoll.getBodies()) {
        EXPECT_GT(part.getPosition().x, 150.0F);
        EXPECT_LT(part.getPosition().y, 162.0F);
    }
}

TEST_F(Assembly2DTest, GrabbersLiftWholeAssemblies) {
    // A grabber holding the end of a chain of ten links lifts the whole chain, because it pulls with the weight of everything joined to the link.
    const std::shared_ptr<const CollisionShape2D> link = CollisionShape2D::make(CollisionShape2D::Box{{20.0F, 8.0F}});
    Body2D previous = world.addBody({.shape = link, .position = {0.0F, 0.0F}});

    for (int index = 1; index < 10; ++index) {
        const Body2D body = world.addBody({.shape = link, .position = {static_cast<float>(index) * 20.0F, 0.0F}});
        static_cast<void>(world.addJoint(Joint2D::Type::Hinge, previous, body, {.point = {static_cast<float>(index) * 20.0F - 10.0F, 0.0F}}));
        previous = body;
    }

    Grabber2D grabber(world, {.pickRadius = 4.0F, .strength = 30.0F});
    ASSERT_TRUE(grabber.grab({0.0F, 0.0F}).has_value());
    EXPECT_NEAR(grabber.getForce(), 30.0F * previous.getMass() * 10.0F * math::Math::kStandardGravity * world.getPixelsPerMeter(), grabber.getForce() * 0.01F);
    grabber.moveTo({0.0F, -300.0F});
    simulate(1.5F);
    EXPECT_LT(previous.getPosition().y, -60.0F);
    EXPECT_NEAR(grabber.getHandle().y, -300.0F, 30.0F);

    // A point and a target that are refused leave the hand as it was.
    EXPECT_THROW(static_cast<void>(grabber.grab({std::nanf(""), 0.0F})), std::invalid_argument);
    EXPECT_THROW(grabber.moveTo({0.0F, std::nanf("")}), std::invalid_argument);
    EXPECT_TRUE(grabber.isHolding());
    EXPECT_EQ(grabber.getTarget(), math::Vec2(0.0F, -300.0F));

    // A point far from every body takes nothing, and the release lets go.
    EXPECT_FALSE(grabber.grab({5000.0F, 5000.0F}).has_value());
    EXPECT_FALSE(grabber.isHolding());
    EXPECT_THROW(Grabber2D(world, {.strength = 0.0F}), std::invalid_argument);
}

TEST_F(Assembly2DTest, OneWayPlatformsDoNotSnapBodiesUpFromInside) {
    // A ball that rises into a platform and stops there falls back under it instead of popping up on top.
    static_cast<void>(world.addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(CollisionShape2D::Box{{200.0F, 40.0F}}), .material = {.oneWay = math::Vec2{0.0F, -1.0F}}, .position = {0.0F, 0.0F}}));
    // From 80 units below the middle of the platform, whose surfaces lie 20 units from it, a throw of this speed peaks above the middle, where the nearest way out is the open side.
    const float speed = std::sqrt(2.0F * 980.0F * 90.0F);
    const Body2D ball = world.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Circle{8.0F}), .position = {0.0F, 80.0F}, .linearVelocity = {0.0F, -speed}});
    float peak = ball.getPosition().y;
    for (int step = 0; step < 120; ++step) {
        world.step(1.0F / 60.0F);
        peak = std::min(peak, ball.getPosition().y);
    }

    EXPECT_LT(peak, -4.0F);
    EXPECT_GT(peak, -20.0F);
    EXPECT_GT(ball.getPosition().y, 20.0F);
}

TEST_F(Assembly2DTest, OneWayPlatformsCatchFastFalls) {
    // Bodies falling fast land on a thin static one-way platform and on a moving one, wherever they hit it.
    const std::shared_ptr<const CollisionShape2D> surface = CollisionShape2D::make(CollisionShape2D::Box{{400.0F, 8.0F}});
    const PhysicsMaterial2D oneWay{.oneWay = math::Vec2{0.0F, -1.0F}};
    static_cast<void>(world.addBody({.type = Body2D::Type::Static, .shape = surface, .material = oneWay, .position = {0.0F, 0.0F}}));
    static_cast<void>(world.addBody({.type = Body2D::Type::Kinematic, .shape = surface, .material = oneWay, .position = {1000.0F, 0.0F}, .linearVelocity = {0.0F, -40.0F}}));
    const std::shared_ptr<const CollisionShape2D> capsule = CollisionShape2D::make(CollisionShape2D::Capsule{{0.0F, -10.0F}, {0.0F, 10.0F}, 8.0F});
    std::vector<Body2D> fallers;
    for (int index = 0; index < 10; ++index) {
        for (const float x : {-180.0F + static_cast<float>(index) * 40.0F, 820.0F + static_cast<float>(index) * 40.0F}) {
            fallers.push_back(world.addBody({.shape = capsule, .position = {x, -300.0F}, .linearVelocity = {0.0F, 1500.0F}, .bullet = x > 500.0F}));
        }
    }

    simulate(1.0F);

    for (const Body2D& body : fallers) {
        EXPECT_LT(body.getPosition().y, -10.0F) << body.getPosition().x;
    }
}

TEST_F(Assembly2DTest, OneWayPlatformsHoldWhatLandsDeepInThem) {
    // A character that falls from the top of a jump onto a platform moves too little per step for continuous collision and lands several units deep, and the platform keeps holding it while the solver pushes it out, from every height.
    PhysicsWorld2D steep({.gravity = {0.0F, 2200.0F}}, backend);
    const std::shared_ptr<const CollisionShape2D> platform = CollisionShape2D::make(CollisionShape2D::Box{{160.0F, 16.0F}});
    for (int drop = 0; drop < 12; ++drop) {
        const float x = static_cast<float>(drop) * 200.0F;
        static_cast<void>(steep.addBody({.type = Body2D::Type::Static, .shape = platform, .material = {.oneWay = math::Vec2{0.0F, -1.0F}}, .position = {x, 8.0F}}));
    }

    const std::shared_ptr<const CollisionShape2D> capsule = CollisionShape2D::make(CollisionShape2D::Capsule{{0.0F, -22.0F}, {0.0F, 22.0F}, 20.0F});
    std::vector<Body2D> heroes;
    for (int drop = 0; drop < 12; ++drop) {
        heroes.push_back(steep.addBody({.shape = capsule, .material = {.friction = 0.0F}, .position = {static_cast<float>(drop) * 200.0F, -42.0F - 20.0F - static_cast<float>(drop) * 7.0F}, .locks = {.rotation = true}}));
    }

    for (int step = 0; step < 120; ++step) {
        steep.step(1.0F / 60.0F);
    }

    for (const Body2D& hero : heroes) {
        EXPECT_NEAR(hero.getPosition().y, -42.0F, 2.0F) << hero.getPosition().x;
    }
}

TEST_F(Assembly2DTest, DropThroughPassesOnePlatform) {
    // A body that drops through the platform it stands on lands on the next one below.
    const std::shared_ptr<const CollisionShape2D> platform = CollisionShape2D::make(CollisionShape2D::Box{{200.0F, 8.0F}});
    for (const float y : {0.0F, 60.0F, 120.0F}) {
        static_cast<void>(world.addBody({.type = Body2D::Type::Static, .shape = platform, .material = {.oneWay = math::Vec2{0.0F, -1.0F}}, .position = {0.0F, y}}));
    }

    Body2D hero = world.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Capsule{{0.0F, -10.0F}, {0.0F, 10.0F}, 8.0F}), .position = {0.0F, -30.0F}, .locks = {.rotation = true}});
    simulate(1.0F);
    EXPECT_NEAR(hero.getPosition().y, -22.0F, 2.0F);

    hero.dropThrough(0.2F);
    simulate(1.0F);
    EXPECT_NEAR(hero.getPosition().y, 38.0F, 2.0F);
    EXPECT_THROW(hero.dropThrough(-1.0F), std::invalid_argument);
}

TEST_F(Assembly2DTest, DropsThroughAFloorThatBecomesOneWayUnderABodyAtRest) {
    Body2D floor = world.addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(CollisionShape2D::Box{{200.0F, 8.0F}})});
    Body2D hero = world.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Capsule{{0.0F, -10.0F}, {0.0F, 10.0F}, 8.0F}), .position = {0.0F, -30.0F}, .locks = {.rotation = true}});
    simulate(1.0F);
    hero.dropThrough(0.2F);
    simulate(0.5F);
    EXPECT_NEAR(hero.getPosition().y, -22.0F, 2.0F);

    floor.setMaterial({.oneWay = math::Vec2{0.0F, -1.0F}});
    simulate(0.5F);
    EXPECT_NEAR(hero.getPosition().y, -22.0F, 2.0F);
    hero.dropThrough(0.2F);
    simulate(0.5F);
    EXPECT_GT(hero.getPosition().y, 30.0F);
}

} // namespace haylen::physics2d
