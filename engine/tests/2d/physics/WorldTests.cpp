#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <numbers>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "2d/physics/box2d/Backend2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/test/FakeDebugDebugDraw.hpp"
#include "support/AllocationTracker.hpp"

namespace haylen::physics2d {

class World2DTest : public ::testing::Test {
  protected:
    static void simulate(PhysicsWorld2D& world, float seconds) {
        for (float time = 0.0F; time < seconds; time += 1.0F / 60.0F) {
            world.step(1.0F / 60.0F);
        }
    }

    [[nodiscard]] static std::shared_ptr<const CollisionShape2D> box(math::Vec2 size) {
        return CollisionShape2D::make(CollisionShape2D::Box{size});
    }

    [[nodiscard]] static std::shared_ptr<const CollisionShape2D> circle(float radius) {
        return CollisionShape2D::make(CollisionShape2D::Circle{radius});
    }

    // Finds the outline with the number of points that only one part of the shape traces.
    [[nodiscard]] static const Body2D::Outline& findOutline(const std::vector<Body2D::Outline>& outlines, std::size_t points) {
        const auto found = std::ranges::find_if(outlines, [points](const Body2D::Outline& outline) { return outline.points.size() == points; });
        if (found == outlines.end()) {
            throw std::runtime_error("No outline has that number of points.");
        }

        return *found;
    }

    std::shared_ptr<box2d::Backend2D> backend = std::make_shared<box2d::Backend2D>();
};

// A push that does not wake acts on an awake body without holding it awake, and leaves a sleeping body asleep.
TEST_F(World2DTest, PushesWithoutWakingWhenTheForceOrTorqueSaysSo) {
    PhysicsWorld2D world({.gravity = {0.0F, 980.0F}, .pixelsPerMeter = 64.0F}, backend);
    static_cast<void>(world.addBody({.type = Body2D::Type::Static, .shape = box({1000.0F, 20.0F}), .position = {0.0F, 400.0F}}));
    Body2D crate = world.addBody({.shape = box({32.0F, 32.0F}), .position = {0.0F, 374.0F}});

    for (int step = 0; step < 180; ++step) {
        crate.applyForce({0.0F, crate.getMass() * 100.0F}, std::nullopt, {.wake = false});
        world.step(1.0F / 60.0F);
    }

    ASSERT_FALSE(crate.isAwake());
    crate.applyForce({crate.getMass() * 5000.0F, 0.0F}, std::nullopt, {.wake = false});
    crate.applyTorque(crate.getInertia() * 50.0F, {.wake = false});
    world.step(1.0F / 60.0F);
    EXPECT_FALSE(crate.isAwake());
    EXPECT_EQ(crate.getLinearVelocity(), haylen::math::Vec2{});

    crate.applyTorque(1.0F);
    EXPECT_TRUE(crate.isAwake());
}

// What the app changes about a sleeping body or about what holds it up reaches it at once, and a body placed again where it stands sleeps on.
TEST_F(World2DTest, WakesWhatAChangeOfABodyReaches) {
    PhysicsWorld2D world({.gravity = {0.0F, 980.0F}, .pixelsPerMeter = 64.0F}, backend);
    Body2D shelf = world.addBody({.type = Body2D::Type::Static, .shape = box({400.0F, 20.0F}), .position = {0.0F, 400.0F}});
    Body2D lift = world.addBody({.type = Body2D::Type::Kinematic, .shape = box({100.0F, 20.0F}), .position = {1000.0F, 400.0F}});
    Body2D hook = world.addBody({.type = Body2D::Type::Static, .shape = circle(4.0F), .position = {2000.0F, 0.0F}});
    Body2D lamp = world.addBody({.shape = circle(8.0F), .position = {2000.0F, 100.0F}});
    static_cast<void>(world.addJoint(Joint2D::Type::Hinge, hook, lamp, {.point = {2000.0F, 0.0F}}));
    std::array<Body2D, 3> crates{world.addBody({.shape = box({32.0F, 32.0F}), .position = {-100.0F, 374.0F}}), world.addBody({.shape = box({32.0F, 32.0F}), .position = {0.0F, 374.0F}}), world.addBody({.shape = box({32.0F, 32.0F}), .position = {100.0F, 374.0F}})};
    Body2D rider = world.addBody({.shape = box({32.0F, 32.0F}), .position = {1000.0F, 374.0F}});
    simulate(world, 3.0F);
    ASSERT_EQ(world.getActiveBodyCount(), 0U);

    // A crate put again where it stands stays asleep, and one put into the air falls back.
    crates[0].setTransform(crates[0].getPosition(), crates[0].getRotation());
    EXPECT_FALSE(crates[0].isAwake());
    crates[0].setTransform({-100.0F, 174.0F}, 0.0F);
    simulate(world, 0.25F);
    EXPECT_GT(crates[0].getPosition().y, 190.0F);
    EXPECT_FALSE(crates[1].isAwake());
    simulate(world, 3.0F);
    ASSERT_EQ(world.getActiveBodyCount(), 0U);

    // What slept on a floor, on a lift and under a hook moves once each of them goes.
    shelf.setTransform({0.0F, 900.0F}, 0.0F);
    lift.setTransform({1000.0F, 900.0F}, 0.0F);
    hook.setTransform({2100.0F, 0.0F}, 0.0F);
    simulate(world, 0.5F);
    for (const Body2D& crate : crates) {
        EXPECT_GT(crate.getPosition().y, 450.0F);
    }
    EXPECT_GT(rider.getPosition().y, 450.0F);
    EXPECT_GT(lamp.getPosition().x, 2005.0F);

    // A crate that sleeps takes off with a gravity of its own, and one whose locks open falls.
    simulate(world, 5.0F);
    crates[1].setAwake(false);
    crates[1].setGravityScale(-1.0F);
    simulate(world, 0.5F);
    EXPECT_LT(crates[1].getPosition().y, 850.0F);
    Body2D held = world.addBody({.shape = box({32.0F, 32.0F}), .position = {500.0F, 0.0F}, .locks = {.x = true, .y = true, .rotation = true}});
    simulate(world, 2.0F);
    ASSERT_FALSE(held.isAwake());
    held.setMotionLocks({});
    simulate(world, 0.5F);
    EXPECT_GT(held.getPosition().y, 50.0F);
}

// A crate that friction alone holds on a slope slides once the slope turns to ice.
TEST_F(World2DTest, WakesWhatRestsOnABodyWithANewMaterial) {
    PhysicsWorld2D world({.gravity = {0.0F, 980.0F}, .pixelsPerMeter = 64.0F}, backend);
    Body2D slope = world.addBody({.type = Body2D::Type::Static, .shape = box({1000.0F, 20.0F}), .material = {.friction = 1.0F}, .rotation = 0.3F});
    const Body2D crate = world.addBody({.shape = box({32.0F, 32.0F}), .material = {.friction = 1.0F}, .position = math::Vec2{0.0F, -26.5F}.rotated(0.3F), .rotation = 0.3F});
    simulate(world, 3.0F);
    ASSERT_FALSE(crate.isAwake());
    const float rest = crate.getPosition().x;
    slope.setMaterial({.friction = 0.0F});
    simulate(world, 0.5F);
    EXPECT_GT(crate.getPosition().x, rest + 10.0F);
}

TEST_F(World2DTest, DropsBodiesOntoGroundAndReportsContacts) {
    PhysicsWorld2D world({.gravity = {0.0F, 980.0F}, .pixelsPerMeter = 64.0F}, backend);
    const Body2D ground = world.addBody({.type = Body2D::Type::Static, .shape = box({1000.0F, 20.0F}), .position = {0.0F, 400.0F}});
    Body2D crate = world.addBody({.shape = box({32.0F, 32.0F}), .material = {.density = 2.0F, .friction = 0.4F}, .position = {0.0F, 0.0F}});

    std::size_t begins = 0;
    std::size_t hits = 0;

    for (int step = 0; step < 120; ++step) {
        world.step(1.0F / 60.0F);
        begins += world.getContactBegins().size();
        hits += world.getContactHits().size();
    }

    EXPECT_NEAR(crate.getPosition().y, 374.0F, 2.0F);
    EXPECT_EQ(begins, 1U);
    EXPECT_GE(hits, 1U);
    EXPECT_EQ(world.getBodyCount(), 2U);
    EXPECT_GT(crate.getMass(), 0.0F);
    EXPECT_EQ(crate.getType(), Body2D::Type::Dynamic);
    EXPECT_EQ(ground.getShape()->getKind(), CollisionShape2D::Kind::Box);
    EXPECT_FLOAT_EQ(crate.getMaterial().friction, 0.4F);
    EXPECT_EQ(world.getGravity(), haylen::math::Vec2(0.0F, 980.0F));

    crate.remove();
    world.step(1.0F / 60.0F);
    EXPECT_FALSE(crate.isValid());
    EXPECT_EQ(world.getBodyCount(), 1U);
    EXPECT_THROW(static_cast<void>(crate.getPosition()), std::logic_error);
    crate.remove();
}

TEST_F(World2DTest, MovesAndConfiguresBodies) {
    PhysicsWorld2D world({.gravity = {}}, backend);
    Body2D body = world.addBody({.shape = circle(16.0F), .position = {10.0F, 20.0F}, .rotation = 0.5F, .linearVelocity = {64.0F, 0.0F}, .linearDamping = 0.5F, .angularDamping = 0.25F, .gravityScale = 2.0F, .locks = {.rotation = true}, .bullet = true});
    EXPECT_EQ(body.getPosition(), haylen::math::Vec2(10.0F, 20.0F));
    EXPECT_NEAR(body.getRotation(), 0.5F, 0.002F);
    EXPECT_EQ(body.getLinearVelocity(), haylen::math::Vec2(64.0F, 0.0F));
    EXPECT_FLOAT_EQ(body.getLinearDamping(), 0.5F);
    EXPECT_FLOAT_EQ(body.getAngularDamping(), 0.25F);
    EXPECT_FLOAT_EQ(body.getGravityScale(), 2.0F);
    EXPECT_TRUE(body.getMotionLocks().rotation);
    EXPECT_TRUE(body.isBullet());

    body.setLinearDamping(0.0F);
    body.setAngularDamping(0.0F);
    body.setGravityScale(1.0F);
    body.setMotionLocks({});
    body.setBullet(false);
    body.setTransform({100.0F, 100.0F}, 0.0F);
    body.setLinearVelocity({});
    body.applyImpulse({body.getMass() * 64.0F, 0.0F});
    simulate(world, 1.0F);
    EXPECT_NEAR(body.getPosition().x, 164.0F, 2.0F);

    body.setLinearVelocity({});
    body.applyForce({0.0F, body.getMass() * 640.0F}, body.getPosition());
    body.applyAngularImpulse(0.1F);
    EXPECT_GT(body.getAngularVelocity(), 0.0F);
    body.setAngularVelocity(0.0F);
    EXPECT_EQ(body.getAngularVelocity(), 0.0F);
    body.applyTorque(1.0F);
    world.step(0.1F);
    EXPECT_GT(body.getLinearVelocity().y, 0.0F);
    EXPECT_GT(body.getAngularVelocity(), 0.0F);

    body.setType(Body2D::Type::Kinematic);
    EXPECT_EQ(body.getType(), Body2D::Type::Kinematic);
    body.setEnabled(false);
    EXPECT_FALSE(body.isEnabled());
    body.setEnabled(true);
    body.setAwake(false);
    EXPECT_FALSE(body.isAwake());
    world.setGravity({0.0F, 10.0F});
    EXPECT_EQ(world.getGravity(), haylen::math::Vec2(0.0F, 10.0F));
}

TEST_F(World2DTest, UsesWorldUnitsForTorquesAndMotors) {
    // A disc spins and a slider moves by the same amounts at every scale, because inertia, torque and force all use world units.
    for (const float scale : {32.0F, 64.0F}) {
        PhysicsWorld2D world({.gravity = {}, .pixelsPerMeter = scale}, backend);
        Body2D disc = world.addBody({.shape = circle(32.0F)});
        const float discInertia = 0.5F * disc.getMass() * 32.0F * 32.0F;
        disc.applyAngularImpulse(discInertia * 2.0F);
        EXPECT_NEAR(disc.getAngularVelocity(), 2.0F, 0.01F);
        disc.applyTorque(discInertia * 4.0F);

        const Body2D wheel = world.addBody({.shape = circle(32.0F), .position = {200.0F, 0.0F}});
        const float wheelInertia = 0.5F * wheel.getMass() * 32.0F * 32.0F;
        world.addJoint(Joint2D::Type::Hinge, wheel, std::nullopt, {.point = {200.0F, 0.0F}, .motor = {.state = Joint2D::MotorState::Velocity, .targetVelocity = 100.0F, .maxTorque = wheelInertia * 4.0F}});
        const Body2D slider = world.addBody({.shape = box({32.0F, 32.0F}), .position = {0.0F, 200.0F}});
        world.addJoint(Joint2D::Type::Slider, slider, std::nullopt, {.point = {0.0F, 200.0F}, .motor = {.state = Joint2D::MotorState::Velocity, .targetVelocity = 10000.0F, .maxForce = slider.getMass() * 60.0F}});

        world.step(0.25F);
        EXPECT_NEAR(disc.getAngularVelocity(), 3.0F, 0.01F) << scale;
        EXPECT_NEAR(wheel.getAngularVelocity(), 1.0F, 0.02F) << scale;
        EXPECT_NEAR(slider.getLinearVelocity().x, 15.0F, 0.3F) << scale;
    }
}

TEST_F(World2DTest, TellsOnceWhenABodyEntersAndLeavesASensor) {
    PhysicsWorld2D world({.gravity = {0.0F, 980.0F}}, backend);
    const Body2D zone = world.addBody({.type = Body2D::Type::Static, .shape = box({200.0F, 40.0F}), .sensor = true, .position = {0.0F, 200.0F}});
    const Body2D ball = world.addBody({.shape = circle(8.0F), .position = {0.0F, 0.0F}});

    std::size_t sensed = 0;
    std::size_t left = 0;

    for (int step = 0; step < 120; ++step) {
        world.step(1.0F / 60.0F);

        for (const SensorEvent2D& event : world.getSensorBegins()) {
            EXPECT_EQ(event.sensor, zone);
            EXPECT_EQ(event.sensorShape, std::nullopt);
            EXPECT_EQ(event.visitor, ball);
            ++sensed;
        }

        left += world.getSensorEnds().size();
    }

    EXPECT_EQ(sensed, 1U);
    EXPECT_EQ(left, 1U);
    EXPECT_TRUE(zone.isSensor());
}

TEST_F(World2DTest, LocksBodiesAlongTheAxesOfTheWorld) {
    // A body locked along x falls straight down whatever pushes it sideways, one locked along y floats at its height under gravity, and one locked in rotation keeps its angle when it is spun.
    PhysicsWorld2D world{{}, backend};
    const Body2D lift = world.addBody({.shape = box({20.0F, 20.0F}), .linearVelocity = {300.0F, 0.0F}, .locks = {.x = true}});
    Body2D sledge = world.addBody({.shape = box({20.0F, 20.0F}), .position = {100.0F, 0.0F}, .linearVelocity = {300.0F, 0.0F}, .locks = {.y = true}});
    Body2D turnstile = world.addBody({.shape = box({80.0F, 10.0F}), .position = {200.0F, -300.0F}, .locks = {.x = true, .y = true}});
    Body2D upright = world.addBody({.shape = box({20.0F, 40.0F}), .position = {300.0F, -600.0F}, .locks = {.rotation = true}});
    turnstile.applyAngularImpulse(turnstile.getInertia() * 3.0F);
    upright.applyAngularImpulse(upright.getInertia() * 3.0F + 1000.0F);
    simulate(world, 0.5F);
    EXPECT_NEAR(lift.getPosition().x, 0.0F, 0.01F);
    EXPECT_GT(lift.getPosition().y, 50.0F);
    EXPECT_NEAR(sledge.getPosition().y, 0.0F, 0.01F);
    EXPECT_GT(sledge.getPosition().x, 200.0F);
    EXPECT_NEAR(turnstile.getPosition().y, -300.0F, 0.01F);
    EXPECT_GT(std::abs(turnstile.getRotation()), 1.0F);
    EXPECT_NEAR(upright.getRotation(), 0.0F, 1e-4F);

    // Locks change while the body runs, so a sledge set free falls.
    EXPECT_TRUE(sledge.getMotionLocks().y);
    sledge.setMotionLocks({});
    EXPECT_FALSE(sledge.getMotionLocks().y);
    simulate(world, 0.5F);
    EXPECT_GT(sledge.getPosition().y, 50.0F);
}

TEST_F(World2DTest, SweepsBodiesFromTheirContinuousThreshold) {
    // A thin sensor in the path of a fast body sees it cross, although the body stands on neither side of it at the end of any step.
    PhysicsWorld2D world({.gravity = {}}, backend);
    static_cast<void>(world.addBody({.type = Body2D::Type::Static, .shape = box({4.0F, 200.0F}), .sensor = true, .position = {200.0F, 0.0F}}));
    Body2D shot = world.addBody({.shape = circle(4.0F), .linearVelocity = {6000.0F, 0.0F}, .bullet = false, .continuousThreshold = 0.1F});
    EXPECT_FLOAT_EQ(shot.getContinuousThreshold(), 0.1F);
    std::size_t seen = 0;

    for (int step = 0; step < 10; ++step) {
        world.step(1.0F / 60.0F);
        seen += world.getSensorBegins().size();
    }

    EXPECT_EQ(seen, 1U);
    EXPECT_GT(shot.getPosition().x, 400.0F);

    shot.setContinuousThreshold(0.5F);
    EXPECT_FLOAT_EQ(shot.getContinuousThreshold(), 0.5F);
    EXPECT_THROW(shot.setContinuousThreshold(-1.0F), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(world.addBody({.continuousThreshold = std::nanf("")})), std::invalid_argument);
}

TEST_F(World2DTest, MergesChainPointsCloserThanTheLinearSlop) {
    // Points a tenth of a world unit apart merge, and so does a loop end that closes on its start, so the outline keeps one segment per side. A chain that merges below four points leaves the body with the shape it had.
    PhysicsWorld2D world{{}, backend};
    const std::vector<haylen::math::Vec2> square{{0.0F, 0.0F}, {100.0F, 0.0F}, {100.1F, 0.0F}, {100.0F, 100.0F}, {0.0F, 100.0F}, {0.0F, 0.1F}};
    Body2D ground = world.addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(CollisionShape2D::Chain{square, true})});
    ASSERT_EQ(ground.getOutlines().size(), 1U);
    EXPECT_EQ(ground.getOutlines()[0].points.size(), 4U);
    const std::vector<haylen::math::Vec2> speck{{0.0F, 0.0F}, {0.1F, 0.0F}, {0.1F, 0.1F}, {0.0F, 0.1F}};
    EXPECT_THROW(ground.setShape(CollisionShape2D::make(CollisionShape2D::Chain{speck, true})), std::invalid_argument);
    EXPECT_EQ(ground.getShape()->getKind(), CollisionShape2D::Kind::Chain);
    ASSERT_EQ(ground.getOutlines().size(), 1U);
    EXPECT_EQ(ground.getOutlines()[0].points.size(), 4U);
}

TEST_F(World2DTest, FindsPointsOnTheDiagonalsOfAPolygon) {
    // The middle of a small box away from the origin of its body lies on both diagonals of the box, where a search for the distance to the box loses its direction.
    PhysicsWorld2D world{{}, backend};
    const CollisionShape2D::Compound placed{{{.shape = box({8.0F, 8.0F}), .position = {-4.0F, 4.0F}}}};
    static_cast<void>(world.addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(placed), .sensor = true, .position = {100.0F, 100.0F}}));
    const PhysicsQueryFilter2D sensors{.sensors = true};
    std::vector<Body2D> bodies;
    world.queryPoint({96.0F, 104.0F}, bodies, sensors);
    EXPECT_EQ(bodies.size(), 1U);
    world.queryPoint({98.0F, 102.0F}, bodies, sensors);
    EXPECT_EQ(bodies.size(), 1U);
    world.queryPoint({91.0F, 104.0F}, bodies, sensors);
    EXPECT_TRUE(bodies.empty());
}

// A body without a shape takes children one by one, each kind with its parts: one for a convex polygon, one for each convex piece of a concave one and one chain for each chain.
TEST_F(World2DTest, BuildsPolygonsChainsAndCapsules) {
    PhysicsWorld2D world{{}, backend};
    Body2D body = world.addBody({.type = Body2D::Type::Static});
    EXPECT_EQ(body.getShape(), nullptr);
    EXPECT_EQ(body.getChildCount(), 0U);

    const std::vector<haylen::math::Vec2> square{{0.0F, 0.0F}, {32.0F, 0.0F}, {32.0F, 32.0F}, {0.0F, 32.0F}};
    EXPECT_EQ(body.addChild({.shape = CollisionShape2D::make(CollisionShape2D::Polygon{square})}), 0U);
    EXPECT_EQ(body.getOutlines().size(), 1U);
    const std::vector<haylen::math::Vec2> dent{{0.0F, 0.0F}, {40.0F, 0.0F}, {20.0F, 10.0F}, {40.0F, 40.0F}, {0.0F, 40.0F}};
    EXPECT_EQ(body.addChild({.shape = CollisionShape2D::make(CollisionShape2D::Polygon{dent}), .position = {100.0F, 0.0F}, .rotation = 0.1F}), 1U);
    EXPECT_EQ(body.getOutlines().size(), 3U);

    const std::vector<haylen::math::Vec2> outline{{0.0F, 0.0F}, {100.0F, 0.0F}, {100.0F, 100.0F}, {0.0F, 100.0F}};
    static_cast<void>(body.addChild({.shape = CollisionShape2D::make(CollisionShape2D::Chain{outline, true})}));
    static_cast<void>(body.addChild({.shape = CollisionShape2D::make(CollisionShape2D::Chain{{{0.0F, 200.0F}, {100.0F, 200.0F}}, false})}));
    EXPECT_EQ(body.getOutlines().size(), 5U);

    const std::size_t capsule = body.addChild({.shape = CollisionShape2D::make(CollisionShape2D::Capsule{{0.0F, 0.0F}, {0.0F, 50.0F}, 10.0F})});
    static_cast<void>(body.addChild({.shape = CollisionShape2D::make(CollisionShape2D::Segment{{0.0F, 0.0F}, {50.0F, 0.0F}})}));
    EXPECT_EQ(body.getChildCount(), 6U);
    EXPECT_EQ(body.getOutlines().size(), 7U);

    body.removeChild(capsule);
    EXPECT_EQ(body.getChildCount(), 5U);
    EXPECT_EQ(body.getOutlines().size(), 6U);
    EXPECT_EQ(std::get<CollisionShape2D::Compound>(body.getShape()->getGeometry()).children.back().shape->getKind(), CollisionShape2D::Kind::Segment);
    EXPECT_THROW(body.removeChild(5), std::out_of_range);
    EXPECT_THROW(PhysicsWorld2D({.pixelsPerMeter = 0.0F}, backend), std::invalid_argument);
}

// What the world cannot build leaves the body as it was, and a body that cannot be made leaves nothing behind.
TEST_F(World2DTest, RejectsWhatTheSimulationCannotHoldBeforeCreatingIt) {
    PhysicsWorld2D world{{}, backend};
    Body2D body = world.addBody();
    const std::shared_ptr<const CollisionShape2D> loop = CollisionShape2D::make(CollisionShape2D::Chain{{{0.0F, 0.0F}, {100.0F, 0.0F}, {100.0F, 100.0F}, {0.0F, 100.0F}}, true});

    EXPECT_THROW(body.setShape(CollisionShape2D::make(CollisionShape2D::Segment{{10.0F, 0.0F}, {10.1F, 0.0F}})), std::invalid_argument);
    EXPECT_THROW(body.setMaterial({.density = -1.0F}), std::invalid_argument);
    EXPECT_THROW(body.setMaterial({.friction = std::numeric_limits<float>::quiet_NaN()}), std::invalid_argument);
    EXPECT_THROW(body.setMaterial({.oneWay = haylen::math::Vec2{}}), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(body.addChild({.shape = loop, .material = PhysicsMaterial2D{.restitution = -0.5F}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(body.addChild({.shape = loop, .sensor = true})), std::invalid_argument);
    EXPECT_EQ(body.getShape(), nullptr);
    EXPECT_FLOAT_EQ(body.getMaterial().density, 1.0F);
    body.setShape(CollisionShape2D::make(CollisionShape2D::Segment{{10.0F, 0.0F}, {11.0F, 0.0F}}));
    EXPECT_EQ(body.getOutlines().size(), 1U);

    EXPECT_THROW(body.setLinearDamping(-1.0F), std::invalid_argument);
    EXPECT_THROW(body.setAngularDamping(std::numeric_limits<float>::infinity()), std::invalid_argument);
    EXPECT_THROW(world.addBody({.linearDamping = -0.1F}), std::invalid_argument);
    EXPECT_THROW(world.addBody({.shape = box({10.0F, 10.0F}), .material = {.restitution = -1.0F}}), std::invalid_argument);
    EXPECT_THROW(world.addBody({.shape = loop, .sensor = true}), std::invalid_argument);
    EXPECT_THROW(world.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Segment{{0.0F, 0.0F}, {0.1F, 0.0F}})}), std::invalid_argument);
    EXPECT_EQ(world.getBodyCount(), 1U);

    std::vector<Body2D> bodies;
    EXPECT_THROW(world.queryRect({0.0F, 0.0F, -10.0F, 10.0F}, bodies), std::invalid_argument);
    world.queryRect({0.0F, 0.0F, 20.0F, 0.0F}, bodies);
    EXPECT_EQ(bodies.size(), 1U);
}

// One number that is not finite, such as one that an app divided by zero, would spread from its body to every body that it meets, so the world refuses it where it comes in and goes on stepping.
TEST_F(World2DTest, RefusesTheNumbersThatWouldSpreadThroughTheWorld) {
    constexpr float kNothing = std::numeric_limits<float>::quiet_NaN();
    constexpr float kEndless = std::numeric_limits<float>::infinity();
    PhysicsWorld2D world{{}, backend};
    Body2D body = world.addBody({.shape = box({10.0F, 10.0F})});
    const std::vector<Body2D> bodies{body};
    const std::vector<std::pair<std::string, std::function<void()>>> refused{
        {"The position of a 2D body must be a vector of two finite numbers.", [&] { static_cast<void>(world.addBody({.position = {kNothing, 0.0F}})); }}, {"The gravity scale of a 2D body must be a finite number.", [&] { static_cast<void>(world.addBody({.gravityScale = kEndless})); }}, {"The position of a 2D body must be a vector of two finite numbers.", [&] { body.setTransform({0.0F, kNothing}, 0.0F); }}, {"The rotation of a 2D body must be a finite number.", [&] { body.moveTo({}, kNothing, 1.0F); }}, {"The rotation of a 2D body must be a finite number.", [&] { world.writeTransforms(bodies, std::array{1.0F, 2.0F, kEndless}); }}, {"The linear velocity of a 2D body must be a vector of two finite numbers.", [&] { body.setLinearVelocity({kEndless, 0.0F}); }}, {"The angular velocity of a 2D body must be a finite number.", [&] { body.setAngularVelocity(kNothing); }}, {"The force of a 2D body must be a vector of two finite numbers.", [&] { body.applyForce({kNothing, 0.0F}); }}, {"The point of a push of a 2D body must be a vector of two finite numbers.", [&] { body.applyImpulse({1.0F, 0.0F}, math::Vec2{kNothing, 0.0F}); }}, {"The torque of a 2D body must be a finite number.", [&] { body.applyTorque(kNothing); }}, {"The gravity of a 2D physics world must be a vector of two finite numbers.", [&] { world.setGravity({0.0F, kNothing}); }}, {"The gravity of a 2D physics world must be a vector of two finite numbers.", [&] { PhysicsWorld2D({.gravity = {kNothing, 0.0F}}, backend); }}, {"A step of a 2D physics world takes a time of zero seconds or more.", [&] { world.step(kNothing); }},
    };

    for (const auto& [sentence, change] : refused) {
        try {
            change();
            ADD_FAILURE() << "The world took a value that it refuses with: " << sentence;
        } catch (const std::invalid_argument& refusal) {
            EXPECT_EQ(refusal.what(), sentence);
        }
    }

    simulate(world, 0.5F);
    EXPECT_EQ(world.getBodyCount(), 1U);
    EXPECT_GT(body.getPosition().y, 0.0F);
    EXPECT_LT(body.getPosition().y, 200.0F);
}

// The simulation of a new world may hand out the body and joint ids of a removed one, as the built-in backend does once it reuses the slot of the world, so a handle checks the key of its world as well.
TEST_F(World2DTest, DetectsHandlesOfADestroyedWorldWhoseSlotANewWorldReuses) {
    Body2D staleBody;
    Joint2D staleJoint;
    {
        PhysicsWorld2D old{{}, backend};
        staleBody = old.addBody({.shape = box({10.0F, 10.0F})});
        staleJoint = old.addJoint(Joint2D::Type::Fixed, staleBody, old.addBody({.position = {20.0F, 0.0F}}));
    }

    PhysicsWorld2D reused{{}, backend};
    const Body2D body = reused.addBody({.shape = box({10.0F, 10.0F})});
    const Joint2D joint = reused.addJoint(Joint2D::Type::Fixed, body, reused.addBody({.position = {20.0F, 0.0F}}));
    EXPECT_EQ(body.getId(), staleBody.getId());
    EXPECT_EQ(joint.getId(), staleJoint.getId());

    EXPECT_TRUE(body.isValid());
    EXPECT_FALSE(staleBody.isValid());
    EXPECT_FALSE(staleJoint.isValid());
    EXPECT_NE(staleBody, body);

    for (const auto& [use, message] : std::array<std::pair<std::function<void()>, std::string>, 3>{{
             {[&staleBody] { static_cast<void>(staleBody.getPosition()); }, "The physics world of the body was destroyed."},
             {[&staleBody] { static_cast<void>(staleBody.getOutlines()); }, "The physics world of the body was destroyed."},
             {[&staleJoint] { static_cast<void>(staleJoint.getLoad()); }, "The physics world of the joint was destroyed."},
         }}) {
        try {
            use();
            ADD_FAILURE() << message;
        } catch (const std::logic_error& error) {
            EXPECT_EQ(std::string(error.what()), message);
        }
    }

    // Destroying through a stale handle leaves the new world alone.
    staleBody.remove();
    staleJoint.remove();
    EXPECT_TRUE(body.isValid() && joint.isValid());
    EXPECT_EQ(reused.getBodyCount(), 2U);
}

// A world destroyed before the object goes ends its bodies, joints and hooks at once, and every later use fails with a sentence instead of reaching the simulation.
TEST_F(World2DTest, DestroysTheWorldBeforeItsObjectGoes) {
    PhysicsWorld2D world{{}, backend};
    Body2D body = world.addBody({.shape = box({10.0F, 10.0F})});
    const Joint2D joint = world.addJoint(Joint2D::Type::Fixed, body, world.addBody({.position = {20.0F, 0.0F}}));
    int hookRuns = 0;
    world.addStepHook(PhysicsWorld2D::StepPhase::Before, [&hookRuns](float) { ++hookRuns; });

    world.destroy();
    world.destroy();
    EXPECT_TRUE(world.isDestroyed());
    EXPECT_FALSE(body.isValid() || joint.isValid());
    EXPECT_EQ(hookRuns, 0);

    std::vector<Body2D> bodies;
    for (const auto& [use, message] : std::array<std::pair<std::function<void()>, std::string>, 6>{{
             {[&world] { world.step(1.0F / 60.0F); }, "The physics world was destroyed."},
             {[&world] { static_cast<void>(world.addBody()); }, "The physics world was destroyed."},
             {[&world, &bodies] { world.queryPoint({0.0F, 0.0F}, bodies); }, "The physics world was destroyed."},
             {[&world] { static_cast<void>(world.raycast(math::Ray2D::between({0.0F, 0.0F}, {10.0F, 0.0F}))); }, "The physics world was destroyed."},
             {[&world] { world.addStepHook(PhysicsWorld2D::StepPhase::After, [](float) {}); }, "The physics world was destroyed."},
             {[&body] { static_cast<void>(body.getPosition()); }, "The physics world of the body was destroyed."},
         }}) {
        try {
            use();
            ADD_FAILURE() << message;
        } catch (const std::logic_error& error) {
            EXPECT_EQ(std::string(error.what()), message);
        }
    }

    // Handles of the destroyed world destroy nothing, so the owners of bodies, such as vehicles and terrains, go quietly after it.
    body.remove();
    EXPECT_FALSE(body.isValid());
}

// A hook may add and remove hooks while the step runs them: each phase runs the hooks it had when it began, except those that ended since, and a step that repeats allocates nothing.
TEST_F(World2DTest, RunsHooksThatAddAndRemoveHooks) {
    PhysicsWorld2D world{{}, backend};
    std::vector<std::string> runs;
    core::Connection second;
    core::Connection first;
    // clang-format off
    first = world.addStepHook(PhysicsWorld2D::StepPhase::Before, [&](float) {
        runs.emplace_back("first");
        first.disconnect();
        second.disconnect();

        for (int index = 0; index < 64; ++index) {
            world.addStepHook(PhysicsWorld2D::StepPhase::Before, [&runs](float) { runs.emplace_back("added"); });
        }
    });
    // clang-format on
    second = world.addStepHook(PhysicsWorld2D::StepPhase::Before, [&runs](float) { runs.emplace_back("second"); });
    core::Connection third = world.addStepHook(PhysicsWorld2D::StepPhase::Before, [&runs](float) { runs.emplace_back("third"); });

    world.step(1.0F / 60.0F);
    EXPECT_EQ(runs, (std::vector<std::string>{"first", "third"}));

    runs.clear();
    world.step(1.0F / 60.0F);
    EXPECT_EQ(runs.size(), 65U);
    EXPECT_EQ(runs.front(), "third");

    third.disconnect();
    runs.reserve(256);
    world.step(1.0F / 60.0F);
    const test::AllocationTracker tracker;
    world.step(1.0F / 60.0F);
    EXPECT_EQ(tracker.getTotal(), 0U);

    // A hook that destroys the world ends the step.
    world.addStepHook(PhysicsWorld2D::StepPhase::Before, [&world](float) { world.destroy(); });
    world.step(1.0F / 60.0F);
    EXPECT_TRUE(world.isDestroyed());
}

TEST_F(World2DTest, RunsNoHookWhoseOwnerEnded) {
    PhysicsWorld2D world{{}, backend};
    std::vector<std::string> runs;
    core::LifetimeSource owner;
    world.addStepHook(PhysicsWorld2D::StepPhase::Before, [&owner](float) { owner.end(); });
    world.addStepHook(PhysicsWorld2D::StepPhase::Before, [&runs](float) { runs.emplace_back("step"); }, owner.getLifetime());
    world.addDestroyHook([&runs] { runs.emplace_back("end"); }, owner.getLifetime());

    // What starts to act on the world while it ends still hears the end.
    world.addDestroyHook([&world, &runs] { world.addDestroyHook([&runs] { runs.emplace_back("late end"); }); });

    world.step(1.0F / 60.0F);
    world.destroy();
    EXPECT_EQ(runs, (std::vector<std::string>{"late end"}));
}

TEST_F(World2DTest, ReportsTheOutlinesOfEveryPart) {
    PhysicsWorld2D world{{}, backend};
    // clang-format off
    const auto expectInWorld = [](haylen::math::Vec2 local, haylen::math::Vec2 placed) {
        EXPECT_NEAR(placed.x, 100.0F - local.y, 1e-3F);
        EXPECT_NEAR(placed.y, 50.0F + local.x, 1e-3F);
    };
    // clang-format on

    // A quarter turn maps the body point (x, y) to (100 - y, 50 + x) in the world, and each kind of part traces its own number of points.
    const CollisionShape2D::Compound parts{{
        {.shape = box({40.0F, 20.0F}), .position = {10.0F, 0.0F}},
        {.shape = circle(12.0F), .position = {0.0F, 30.0F}},
        {.shape = CollisionShape2D::make(CollisionShape2D::Capsule{{0.0F, -10.0F}, {0.0F, 10.0F}, 6.0F})},
        {.shape = CollisionShape2D::make(CollisionShape2D::Segment{{-50.0F, 0.0F}, {50.0F, 0.0F}})},
    }};
    const Body2D body = world.addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(parts), .position = {100.0F, 50.0F}, .rotation = std::numbers::pi_v<float> * 0.5F});
    const std::vector<Body2D::Outline> outlines = body.getOutlines();
    ASSERT_EQ(outlines.size(), 4U);
    EXPECT_EQ(body.getShape()->getKind(), CollisionShape2D::Kind::Compound);

    const Body2D::Outline& corners = findOutline(outlines, 4);
    EXPECT_TRUE(corners.closed);

    for (const haylen::math::Vec2 point : corners.points) {
        EXPECT_NEAR(std::abs(point.y - 50.0F - 10.0F), 20.0F, 1e-3F);
        EXPECT_NEAR(std::abs(100.0F - point.x), 10.0F, 1e-3F);
    }

    const Body2D::Outline& round = findOutline(outlines, 16);
    EXPECT_TRUE(round.closed);

    for (const haylen::math::Vec2 point : round.points) {
        EXPECT_NEAR(haylen::math::Vec2::distance(point, {70.0F, 50.0F}), 12.0F, 1e-3F);
    }

    // Every point of the outline of a capsule lies its radius away from the segment between its centers, which runs from (90, 50) to (110, 50) in the world.
    const Body2D::Outline& pill = findOutline(outlines, 18);
    EXPECT_TRUE(pill.closed);

    for (const haylen::math::Vec2 point : pill.points) {
        EXPECT_NEAR(haylen::math::Vec2::distance(point, {std::clamp(point.x, 90.0F, 110.0F), 50.0F}), 6.0F, 1e-3F);
    }

    const Body2D::Outline& line = findOutline(outlines, 2);
    EXPECT_FALSE(line.closed);
    expectInWorld({-50.0F, 0.0F}, line.points[0]);
    expectInWorld({50.0F, 0.0F}, line.points[1]);

    // Chains join their segments into one outline, closed for a loop and from the first to the last point for an open chain.
    const CollisionShape2D::Compound chains{{
        {.shape = CollisionShape2D::make(CollisionShape2D::Chain{{{0.0F, 0.0F}, {100.0F, 0.0F}, {100.0F, 100.0F}, {0.0F, 100.0F}}, true})},
        {.shape = CollisionShape2D::make(CollisionShape2D::Chain{{{0.0F, 200.0F}, {50.0F, 200.0F}, {100.0F, 210.0F}, {150.0F, 200.0F}, {200.0F, 200.0F}}, false})},
    }};
    const Body2D ground = world.addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(chains)});
    const std::vector<Body2D::Outline> traced = ground.getOutlines();
    ASSERT_EQ(traced.size(), 2U);
    const Body2D::Outline& closed = traced[0].closed ? traced[0] : traced[1];
    const Body2D::Outline& open = traced[0].closed ? traced[1] : traced[0];
    EXPECT_EQ(closed.points, std::vector<haylen::math::Vec2>({{0.0F, 0.0F}, {100.0F, 0.0F}, {100.0F, 100.0F}, {0.0F, 100.0F}}));
    EXPECT_FALSE(open.closed);
    EXPECT_EQ(open.points, std::vector<haylen::math::Vec2>({{0.0F, 200.0F}, {50.0F, 200.0F}, {100.0F, 210.0F}, {150.0F, 200.0F}, {200.0F, 200.0F}}));
}

TEST_F(World2DTest, ConnectsBodiesWithJoints) {
    PhysicsWorld2D world({.gravity = {0.0F, 980.0F}}, backend);
    const Body2D anchor = world.addBody({.type = Body2D::Type::Static, .shape = circle(4.0F), .position = {0.0F, 0.0F}});

    std::vector<Joint2D> joints;
    std::vector<Body2D> bobs;

    // Each bob hangs from the world: a distance joint holds it at its point 100 units from the origin, a hinge turns it around the origin, and the others hold it where it stands.
    for (const Joint2D::Type type : {Joint2D::Type::Distance, Joint2D::Type::Hinge, Joint2D::Type::Slider, Joint2D::Type::Fixed, Joint2D::Type::Wheel, Joint2D::Type::Target, Joint2D::Type::Motor}) {
        const Body2D bob = world.addBody({.shape = circle(8.0F), .filter = {.group = -1}, .position = {100.0F, 0.0F}});
        bobs.push_back(bob);
        const bool slides = type == Joint2D::Type::Slider || type == Joint2D::Type::Wheel;
        Joint2D::Options options{.point = type == Joint2D::Type::Hinge ? math::Vec2{} : math::Vec2{100.0F, 0.0F}, .axis = {0.0F, 1.0F}, .motor = {.maxForce = 10.0F, .maxTorque = 10.0F}};
        if (type == Joint2D::Type::Distance) {
            options.secondPoint = math::Vec2{};
        }

        if (slides) {
            options.lower = -1.0F;
            options.upper = 1.0F;
            options.motor.state = Joint2D::MotorState::Velocity;
        }

        joints.push_back(world.addJoint(type, bob, std::nullopt, options));
        EXPECT_TRUE(joints.back().isValid());
        EXPECT_FALSE(joints.back().getSecond().has_value());
    }

    simulate(world, 0.5F);

    EXPECT_NEAR(bobs[0].getPosition().getLength(), 100.0F, 1.0F);
    EXPECT_NEAR(bobs[1].getPosition().getLength(), 100.0F, 1.0F);
    EXPECT_GT(bobs[1].getPosition().y, 90.0F);

    const Joint2D::Motor drive{.state = Joint2D::MotorState::Velocity, .maxForce = 10.0F, .maxTorque = 10.0F};
    joints[1].setMotor({.state = drive.state, .targetVelocity = 2.0F, .maxTorque = drive.maxTorque});
    joints[2].setMotor({.state = drive.state, .targetVelocity = 64.0F, .maxForce = drive.maxForce});
    joints[4].setMotor({.state = drive.state, .targetVelocity = 1.0F, .maxTorque = drive.maxTorque});
    joints[5].setTarget({50.0F, 50.0F});
    EXPECT_FLOAT_EQ(joints[1].getMotor().targetVelocity, 2.0F);
    EXPECT_NEAR(joints[2].getMotor().targetVelocity, 64.0F, 1e-3F);
    EXPECT_FLOAT_EQ(joints[4].getMotor().targetVelocity, 1.0F);
    EXPECT_NEAR(joints[5].getTarget().x, 50.0F, 1e-3F);
    EXPECT_NEAR(joints[6].getMotor().maxTorque, 10.0F, 1e-3F);
    EXPECT_THROW(joints[3].setMotor(drive), std::logic_error);
    EXPECT_THROW(static_cast<void>(joints[3].getMotor()), std::logic_error);
    EXPECT_THROW(joints[0].setTarget({}), std::logic_error);
    EXPECT_THROW(static_cast<void>(joints[1].getTarget()), std::logic_error);

    joints[0].remove();
    EXPECT_FALSE(joints[0].isValid());
    EXPECT_THROW(joints[0].setMotor(drive), std::logic_error);
    joints[0].remove();

    // A filter joint lets a crate fall through the floor it would otherwise land on.
    const Body2D floor = world.addBody({.type = Body2D::Type::Static, .shape = box({200.0F, 20.0F}), .position = {500.0F, 200.0F}});
    const Body2D ghost = world.addBody({.shape = box({20.0F, 20.0F}), .position = {500.0F, 100.0F}});
    const Body2D solid = world.addBody({.shape = box({20.0F, 20.0F}), .position = {560.0F, 100.0F}});
    const Joint2D filter = world.addJoint(Joint2D::Type::Filter, floor, ghost);
    EXPECT_EQ(filter.getFirst(), floor);
    EXPECT_EQ(filter.getSecond(), ghost);
    simulate(world, 1.0F);
    EXPECT_GT(ghost.getPosition().y, 300.0F);
    EXPECT_LT(solid.getPosition().y, 200.0F);

    PhysicsWorld2D other{{}, backend};
    const Body2D stranger = other.addBody();
    EXPECT_THROW(world.addJoint(Joint2D::Type::Fixed, anchor, stranger), std::invalid_argument);

    // The world refuses a distance joint between points in one place, limits of a hinge near a half turn, limits in the wrong order and limits of a joint without them.
    EXPECT_THROW(world.addJoint(Joint2D::Type::Distance, anchor, ghost), std::invalid_argument);
    EXPECT_TRUE(world.addJoint(Joint2D::Type::Distance, anchor, ghost, {.restLength = 1.0F}).isValid());
    EXPECT_THROW(world.addJoint(Joint2D::Type::Hinge, anchor, ghost, {.lower = -3.13F, .upper = 0.0F}), std::invalid_argument);
    EXPECT_THROW(world.addJoint(Joint2D::Type::Hinge, anchor, ghost, {.lower = 0.5F, .upper = -0.5F}), std::invalid_argument);
    EXPECT_THROW(world.addJoint(Joint2D::Type::Slider, anchor, ghost, {.lower = 10.0F, .upper = -10.0F}), std::invalid_argument);
    EXPECT_THROW(world.addJoint(Joint2D::Type::Wheel, anchor, ghost, {.lower = 10.0F, .upper = -10.0F}), std::invalid_argument);
    EXPECT_THROW(world.addJoint(Joint2D::Type::Fixed, anchor, ghost, {.lower = -1.0F, .upper = 1.0F}), std::invalid_argument);
    EXPECT_THROW(world.addJoint(Joint2D::Type::Slider, anchor, ghost, {.axis = {}}), std::invalid_argument);
    EXPECT_TRUE(world.addJoint(Joint2D::Type::Hinge, anchor, ghost, {.lower = -3.1F, .upper = 3.1F}).isValid());
}

TEST_F(World2DTest, MeasuresJointAnglesFromThePoseAtCreation) {
    // A tight hinge limit and a slider both keep a body turned the way it was when they held it to the world.
    PhysicsWorld2D world({.gravity = {}}, backend);
    const Body2D hinged = world.addBody({.shape = box({40.0F, 10.0F}), .position = {100.0F, 0.0F}, .rotation = 1.0F, .angularVelocity = 0.5F});
    const Body2D slider = world.addBody({.shape = box({20.0F, 20.0F}), .position = {0.0F, 100.0F}, .rotation = 0.8F, .linearVelocity = {20.0F, 0.0F}});
    world.addJoint(Joint2D::Type::Hinge, hinged, std::nullopt, {.point = {100.0F, 0.0F}, .lower = -0.1F, .upper = 0.1F});
    world.addJoint(Joint2D::Type::Slider, slider, std::nullopt, {.point = {0.0F, 100.0F}});

    simulate(world, 1.0F);
    EXPECT_NEAR(hinged.getRotation(), 1.1F, 0.02F);
    EXPECT_NEAR(slider.getRotation(), 0.8F, 0.01F);
    EXPECT_GT(slider.getPosition().x, 10.0F);
}

TEST_F(World2DTest, HashesTheStateOfEveryBodyAndJoint) {
    // Two worlds that run the same steps hash alike, and a joint that pulls a body changes the hash of the whole world.
    std::vector<std::uint64_t> hashes;
    for (const bool hinged : {false, false, true}) {
        PhysicsWorld2D world({.gravity = {0.0F, 980.0F}}, backend);
        const Body2D bob = world.addBody({.shape = circle(8.0F), .position = {100.0F, 0.0F}});
        static_cast<void>(world.addBody({.type = Body2D::Type::Static, .shape = box({400.0F, 20.0F}), .position = {0.0F, 300.0F}}));
        if (hinged) {
            world.addJoint(Joint2D::Type::Hinge, bob, std::nullopt, {.point = {0.0F, 0.0F}});
        }

        simulate(world, 0.5F);
        hashes.push_back(world.computeStateHash());
    }

    EXPECT_EQ(hashes[0], hashes[1]);
    EXPECT_NE(hashes[0], hashes[2]);
}

TEST_F(World2DTest, DrawsEveryShapeAndJointForDebugging) {
    PhysicsWorld2D world{{}, backend};
    const CollisionShape2D::Compound parts{{
        {.shape = box({20.0F, 20.0F})},
        {.shape = circle(6.0F), .position = {30.0F, 0.0F}},
        {.shape = CollisionShape2D::make(CollisionShape2D::Capsule{{0.0F, 40.0F}, {20.0F, 40.0F}, 4.0F})},
        {.shape = CollisionShape2D::make(CollisionShape2D::Segment{{0.0F, 60.0F}, {20.0F, 60.0F}})},
    }};
    const Body2D body = world.addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(parts)});
    const Body2D dynamic = world.addBody({.shape = circle(5.0F), .position = {100.0F, 0.0F}});

    test::FakeDebugDebugDraw drawing;
    std::vector<math::Vec3> corners;
    std::vector<std::pair<math::Vec3, float>> rings;
    std::vector<std::pair<math::Vec3, math::Vec3>> lines;
    // clang-format off
    drawing.answers.drawOutline = [&corners](std::span<const HaylenVec3> points, float, math::Color) {
        for (const HaylenVec3& point : points) {
            corners.emplace_back(point.x, point.y, point.z);
        }
    };
    drawing.answers.drawRing = [&rings](math::Vec3 center, float radius, float, math::Color) {
        rings.emplace_back(center, radius);
    };
    drawing.answers.drawLine = [&lines](math::Vec3 from, math::Vec3 to, float, math::Color) {
        lines.emplace_back(from, to);
    };
    // clang-format on
    world.debugDraw(drawing.getClient());

    // The capsule draws as its two ends and the line between them.
    const std::vector<math::Vec3> square{{-10.0F, -10.0F, 0.0F}, {10.0F, -10.0F, 0.0F}, {10.0F, 10.0F, 0.0F}, {-10.0F, 10.0F, 0.0F}};
    const std::vector<std::pair<math::Vec3, float>> circles{{{30.0F, 0.0F, 0.0F}, 6.0F}, {{0.0F, 40.0F, 0.0F}, 4.0F}, {{20.0F, 40.0F, 0.0F}, 4.0F}, {{100.0F, 0.0F, 0.0F}, 5.0F}};
    const std::vector<std::pair<math::Vec3, math::Vec3>> sides{{{0.0F, 40.0F, 0.0F}, {20.0F, 40.0F, 0.0F}}, {{0.0F, 60.0F, 0.0F}, {20.0F, 60.0F, 0.0F}}};
    EXPECT_TRUE(std::ranges::is_permutation(corners, square));
    EXPECT_TRUE(std::ranges::is_permutation(rings, circles));
    EXPECT_TRUE(std::ranges::is_permutation(lines, sides));

    // A joint adds lines that start at its point.
    world.addJoint(Joint2D::Type::Hinge, body, dynamic, {.point = {100.0F, 0.0F}});
    lines.clear();
    world.debugDraw(drawing.getClient());
    // clang-format off
    EXPECT_TRUE(std::ranges::any_of(lines, [](const std::pair<math::Vec3, math::Vec3>& line) { return line.first == math::Vec3{100.0F, 0.0F, 0.0F}; }));
    // clang-format on
}

} // namespace haylen::physics2d
