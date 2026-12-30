#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <variant>
#include <vector>

#include "3d/physics/jolt/Backend3D.hpp"
#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/3d/physics/Joint3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/math/Mat3.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "support/AllocationTracker.hpp"

namespace haylen::physics3d {

class PhysicsBody3DTest : public ::testing::Test {
  protected:
    static constexpr float kStep = 1.0F / 60.0F;
    static constexpr float kRestTolerance = 0.005F;

    [[nodiscard]] std::shared_ptr<const CollisionShape3D> make(CollisionShape3D::Geometry geometry, float density = 1000.0F) const {
        return backend->createShape({.geometry = std::move(geometry), .density = density});
    }

    // A floor whose top lies at zero, a hundred meters wide.
    Body3D addFloor(PhysicsWorld3D& world, float friction = 0.5F) const {
        return world.addBody({.type = Body3D::Type::Static, .shape = make(CollisionShape3D::Box{.size = {100.0F, 1.0F, 100.0F}}), .position = {0.0F, -0.5F, 0.0F}, .friction = friction});
    }

    // A body at rest sits on what holds it, within the overlap that the solver leaves to keep piles steady.
    static void expectResting(float height, float expected) {
        EXPECT_LE(height, expected + kRestTolerance);
        EXPECT_GE(height, expected - WorldSettings3D{}.penetrationSlop - kRestTolerance);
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
    std::shared_ptr<const CollisionShape3D> crate = make(CollisionShape3D::Box{.size = {1.0F, 1.0F, 1.0F}});
};

TEST_F(PhysicsBody3DTest, LetsASphereFallOntoTheFloorAndRest) {
    PhysicsWorld3D world({}, backend);
    addFloor(world);
    const Body3D body = world.addBody({.shape = ball, .position = {0.0F, 3.0F, 0.0F}});
    EXPECT_EQ(body.getType(), Body3D::Type::Dynamic);
    EXPECT_NEAR(body.getMass(), 4.0F / 3.0F * math::Math::kPi * 0.015625F * 1000.0F, 0.5F);

    run(world, 240);
    expectResting(body.getPosition().y, 0.25F);
    EXPECT_FALSE(body.isAwake());
    EXPECT_EQ(world.getStats().bodies, 2);
}

TEST_F(PhysicsBody3DTest, StopsAFastSphereAtAThinWallOnlyWithLinearCast) {
    PhysicsWorld3D world({.gravity = {}}, backend);
    world.addBody({.type = Body3D::Type::Static, .shape = make(CollisionShape3D::Box{.size = {0.05F, 4.0F, 4.0F}}), .position = {5.0F, 0.0F, 0.0F}});
    const std::shared_ptr<const CollisionShape3D> bullet = make(CollisionShape3D::Sphere{.radius = 0.05F});
    const Body3D swept = world.addBody({.shape = bullet, .position = {0.0F, 1.0F, 0.0F}, .linearVelocity = {400.0F, 0.0F, 0.0F}, .motionQuality = Body3D::MotionQuality::LinearCast, .linearDamping = 0.0F});
    const Body3D jumping = world.addBody({.shape = bullet, .position = {0.0F, -1.0F, 0.0F}, .linearVelocity = {400.0F, 0.0F, 0.0F}, .linearDamping = 0.0F});
    run(world, 6);
    EXPECT_LT(swept.getPosition().x, 5.0F);
    EXPECT_GT(jumping.getPosition().x, 5.0F);
    EXPECT_EQ(swept.getMotionQuality(), Body3D::MotionQuality::LinearCast);
}

TEST_F(PhysicsBody3DTest, MovesByForcesImpulsesAndTorquesAtTheirPoints) {
    PhysicsWorld3D world({.gravity = {}}, backend);
    Body3D body = world.addBody({.shape = crate, .mass = 2.0F, .linearDamping = 0.0F, .angularDamping = 0.0F});
    EXPECT_NEAR(body.getMass(), 2.0F, 1.0e-5F);

    body.applyImpulse({4.0F, 0.0F, 0.0F});
    EXPECT_NEAR(body.getLinearVelocity().x, 2.0F, 1.0e-5F);

    body.applyImpulse({0.0F, 0.0F, 1.0F}, math::Vec3{0.5F, 0.0F, 0.0F});
    EXPECT_LT(body.getAngularVelocity().y, 0.0F);

    body.setLinearVelocity({});
    body.setAngularVelocity({});
    body.applyForce({0.0F, 6.0F, 0.0F});
    world.step(kStep);
    EXPECT_NEAR(body.getLinearVelocity().y, 3.0F * kStep, 1.0e-4F);

    // A cube of 2 kilograms and 1 meter turns with an inertia of a third.
    body.applyTorque({0.0F, 0.0F, 1.0F});
    world.step(kStep);
    EXPECT_NEAR(body.getAngularVelocity().z, 3.0F * kStep, 1.0e-4F);
    body.applyAngularImpulse({0.0F, 0.0F, 1.0F});
    EXPECT_NEAR(body.getAngularVelocity().z, 3.0F * kStep + 3.0F, 1.0e-3F);
    EXPECT_GT(body.getVelocityAt(body.getWorldCenter() + math::Vec3{1.0F, 0.0F, 0.0F}).y, body.getLinearVelocity().y);
}

TEST_F(PhysicsBody3DTest, KeepsTheAxesItLocksAndTheGravityItScales) {
    PhysicsWorld3D world({}, backend);
    Body3D sliding = world.addBody({.shape = crate, .linearVelocity = {1.0F, 0.0F, 1.0F}, .locks = {.y = true, .z = true, .rotationX = true}});
    Body3D floating = world.addBody({.shape = ball, .position = {5.0F, 0.0F, 0.0F}, .gravityScale = 0.0F});
    run(world, 30);
    EXPECT_NEAR(sliding.getPosition().y, 0.0F, 1.0e-5F);
    EXPECT_NEAR(sliding.getPosition().z, 0.0F, 1.0e-5F);
    EXPECT_GT(sliding.getPosition().x, 0.3F);
    EXPECT_EQ(sliding.getMotionLocks(), (Body3D::MotionLocks{.y = true, .z = true, .rotationX = true}));
    EXPECT_NEAR(floating.getPosition().y, 0.0F, 1.0e-5F);

    floating.setGravityScale(1.0F);
    run(world, 30);
    EXPECT_LT(floating.getPosition().y, -0.5F);

    sliding.setMotionLocks({});
    run(world, 30);
    EXPECT_LT(sliding.getPosition().y, -0.5F);
}

TEST_F(PhysicsBody3DTest, SlowsByItsDampingAndKeepsUnderItsSpeedLimits) {
    PhysicsWorld3D world({.gravity = {}}, backend);
    Body3D damped = world.addBody({.shape = ball, .linearVelocity = {10.0F, 0.0F, 0.0F}, .linearDamping = 2.0F});
    Body3D limited = world.addBody({.shape = ball, .position = {0.0F, 5.0F, 0.0F}, .linearVelocity = {20.0F, 0.0F, 0.0F}, .linearDamping = 0.0F, .maxLinearSpeed = 20.0F});
    limited.applyImpulse({limited.getMass() * 30.0F, 0.0F, 0.0F});
    run(world, 60);
    EXPECT_LT(damped.getLinearVelocity().x, 2.0F);
    EXPECT_NEAR(limited.getLinearVelocity().x, 20.0F, 1.0e-3F);

    damped.setAngularDamping(1.5F);
    damped.setMaxAngularSpeed(3.0F);
    damped.setMaxLinearSpeed(4.0F);
    EXPECT_FLOAT_EQ(damped.getAngularDamping(), 1.5F);
    EXPECT_FLOAT_EQ(damped.getMaxAngularSpeed(), 3.0F);
    EXPECT_FLOAT_EQ(damped.getMaxLinearSpeed(), 4.0F);
    EXPECT_EQ(refusal<std::invalid_argument>([&] { limited.setLinearVelocity({30.0F, 0.0F, 0.0F}); }), "The linear velocity of a 3D body is faster than its max linear speed of 20. Raise the max linear speed or give a slower velocity.");
}

TEST_F(PhysicsBody3DTest, TakesTheMassInertiaAndCenterOfMassItIsGiven) {
    PhysicsWorld3D world({.gravity = {}}, backend);
    Body3D body = world.addBody({.shape = crate, .inertia = math::Vec3{1.0F, 2.0F, 3.0F}, .centerOfMass = math::Vec3{0.0F, -0.4F, 0.0F}});
    EXPECT_NEAR(body.getMass(), 1000.0F, 0.5F);
    EXPECT_NEAR(body.getInertia().y, 2.0F, 1.0e-4F);
    EXPECT_NEAR(body.getCenterOfMass().y, -0.4F, 1.0e-5F);
    EXPECT_NEAR(body.getWorldCenter().y, -0.4F, 1.0e-5F);
    EXPECT_NEAR(body.getPosition().y, 0.0F, 1.0e-5F);

    body.setMass(10.0F);
    EXPECT_NEAR(body.getMass(), 10.0F, 1.0e-4F);
    body.applyImpulse({10.0F, 0.0F, 0.0F});
    EXPECT_NEAR(body.getLinearVelocity().x, 1.0F, 1.0e-4F);

    body.resetMass();
    EXPECT_NEAR(body.getMass(), 1000.0F, 0.5F);
    EXPECT_NEAR(body.getCenterOfMass().y, 0.0F, 1.0e-5F);
    EXPECT_NEAR(body.getInertia().y, 1000.0F / 6.0F, 1.0F);
}

// The inverse inertia turns with the body into the axes of the world, so a quarter turn around up swaps its values along x and z, and an axis that a lock holds turns with nothing.
TEST_F(PhysicsBody3DTest, ReadsItsInverseInertiaInTheAxesOfTheWorld) {
    PhysicsWorld3D world({.gravity = {}}, backend);
    const math::Quat turn = math::Quat::fromAxisAngle(math::Vec3::up(), math::Math::kPi * 0.5F);
    const Body3D turned = world.addBody({.shape = crate, .rotation = turn, .inertia = math::Vec3{1.0F, 2.0F, 4.0F}});
    const math::Mat3 inverse = turned.getInverseInertia();
    EXPECT_NEAR(inverse.getColumn(0).x, 0.25F, 1.0e-4F);
    EXPECT_NEAR(inverse.getColumn(1).y, 0.5F, 1.0e-4F);
    EXPECT_NEAR(inverse.getColumn(2).z, 1.0F, 1.0e-4F);
    EXPECT_NEAR(inverse.getColumn(0).z, 0.0F, 1.0e-4F);

    const Body3D locked = world.addBody({.shape = crate, .locks = {.rotationX = true}, .inertia = math::Vec3{1.0F, 2.0F, 4.0F}});
    EXPECT_NEAR(locked.getInverseInertia().getColumn(0).x, 0.0F, 1.0e-6F);
    EXPECT_NEAR(locked.getInverseInertia().getColumn(2).z, 0.25F, 1.0e-4F);

    const Body3D floor = addFloor(world);
    EXPECT_EQ(refusal<std::logic_error>([&] { static_cast<void>(floor.getInverseInertia()); }), "Only a dynamic 3D body has an inverse inertia.");
}

TEST_F(PhysicsBody3DTest, BouncesAndSlidesByTheRulesThatCombineItsMaterial) {
    PhysicsWorld3D world({}, backend);
    addFloor(world, 0.0F);
    const Body3D bouncing = world.addBody({.shape = ball, .position = {-2.0F, 2.0F, 0.0F}, .restitution = 0.9F, .restitutionCombine = Body3D::CombineRule::Maximum});
    const Body3D dull = world.addBody({.shape = ball, .position = {2.0F, 2.0F, 0.0F}, .restitution = 0.9F, .restitutionCombine = Body3D::CombineRule::Minimum});
    run(world, 45);
    float highest = 0.0F;
    for (int step = 0; step < 60; ++step) {
        world.step(kStep);
        highest = std::max(highest, bouncing.getPosition().y);
        EXPECT_LT(dull.getPosition().y, 0.5F);
    }

    EXPECT_GT(highest, 1.0F);
    EXPECT_EQ(bouncing.getRestitutionCombine(), Body3D::CombineRule::Maximum);

    PhysicsWorld3D slope({}, backend);
    const math::Quat tilt = math::Quat::fromAxisAngle({0.0F, 0.0F, 1.0F}, 0.3F);
    slope.addBody({.type = Body3D::Type::Static, .shape = make(CollisionShape3D::Box{.size = {40.0F, 1.0F, 40.0F}}), .position = {0.0F, -0.5F, 0.0F}, .rotation = tilt, .friction = 1.0F});
    const math::Vec3 above = math::Vec3{0.0F, -0.5F, 0.0F} + tilt.rotate({0.0F, 1.0F, 0.0F});
    const Body3D gripping = slope.addBody({.shape = crate, .position = above + math::Vec3{0.0F, 0.0F, -3.0F}, .rotation = tilt, .friction = 1.0F});
    const Body3D holding = slope.addBody({.shape = crate, .position = above + math::Vec3{0.0F, 0.0F, 6.0F}, .rotation = tilt, .friction = 0.2F});
    const Body3D slipping = slope.addBody({.shape = crate, .position = above + math::Vec3{0.0F, 0.0F, 3.0F}, .rotation = tilt, .friction = 0.2F, .frictionCombine = Body3D::CombineRule::Multiply});
    Body3D sliding = slope.addBody({.shape = crate, .position = above, .rotation = tilt, .friction = 0.0F, .frictionCombine = Body3D::CombineRule::Minimum});
    run(slope, 60);
    EXPECT_NEAR(gripping.getPosition().x, above.x, 0.05F);
    EXPECT_NEAR(holding.getPosition().x, above.x, 0.05F);
    EXPECT_LT(slipping.getPosition().x, above.x - 0.3F);
    EXPECT_LT(sliding.getPosition().x, above.x - 0.5F);

    sliding.setFrictionCombine(Body3D::CombineRule::Maximum);
    EXPECT_EQ(sliding.getFrictionCombine(), Body3D::CombineRule::Maximum);
}

TEST_F(PhysicsBody3DTest, LetsSensorsAndBodiesThatAreNotEnabledPassThrough) {
    PhysicsWorld3D world({}, backend);
    addFloor(world);
    Body3D sensor = world.addBody({.type = Body3D::Type::Static, .shape = crate, .position = {0.0F, 2.0F, 0.0F}, .sensor = true});
    const Body3D falling = world.addBody({.shape = ball, .position = {0.0F, 4.0F, 0.0F}});
    Body3D ghost = world.addBody({.shape = ball, .position = {3.0F, 2.0F, 0.0F}, .enabled = false});
    run(world, 180);
    expectResting(falling.getPosition().y, 0.25F);
    EXPECT_TRUE(sensor.isSensor());
    EXPECT_FALSE(ghost.isEnabled());
    EXPECT_NEAR(ghost.getPosition().y, 2.0F, 1.0e-6F);

    ghost.setEnabled(true);
    run(world, 120);
    expectResting(ghost.getPosition().y, 0.25F);

    sensor.setSensor(false);
    sensor.setCollideWithStatic(true);
    EXPECT_FALSE(sensor.isSensor());
    EXPECT_TRUE(sensor.isCollidingWithStatic());
}

// A crate in the inventory of a player still hangs from its rope and takes the pushes of the game, which reach it only once it returns.
TEST_F(PhysicsBody3DTest, LeavesABodyThatIsNotEnabledStillWhateverPushesOrHoldsIt) {
    PhysicsWorld3D world({}, backend);
    Body3D stored = world.addBody({.shape = crate, .position = {0.0F, 10.0F, 0.0F}, .enabled = false});
    const Body3D hanging = world.addBody({.shape = crate, .position = {0.0F, 8.0F, 0.0F}});
    Joint3D rope = world.addJoint(Joint3D::Type::Point, hanging, stored, {.point = {0.0F, 9.0F, 0.0F}});
    stored.applyForce({0.0F, 0.0F, 5000.0F});
    stored.applyTorque({0.0F, 500.0F, 0.0F});
    EXPECT_FALSE(stored.applyBuoyancy({.surface = {0.0F, 20.0F, 0.0F}}, kStep));
    run(world, 30);
    EXPECT_FALSE(stored.isAwake());
    EXPECT_EQ(stored.getPosition(), math::Vec3(0.0F, 10.0F, 0.0F));
    EXPECT_NEAR(hanging.getPosition().y, 8.0F - 0.5F * math::Math::kStandardGravity * 0.25F, 0.1F);
    EXPECT_EQ(rope.getLoad().force, 0.0F);

    rope.remove();
    EXPECT_FALSE(stored.isAwake());
    stored.setEnabled(true);
    run(world, 30);
    EXPECT_LT(stored.getPosition().y, 9.0F);
}

// A crate that sleeps on a shelf falls once the shelf goes, moves away or stops holding it, and sleeps on while the app places the shelf again where it stands.
TEST_F(PhysicsBody3DTest, WakesWhatRestsOnABodyThatStopsHoldingIt) {
    // clang-format off
    const std::array<void (*)(Body3D&, const std::shared_ptr<const CollisionShape3D>&), 6> changes{
        [](Body3D& shelf, const auto&) { shelf.remove(); },
        [](Body3D& shelf, const auto&) { shelf.setEnabled(false); },
        [](Body3D& shelf, const auto&) { shelf.setPosition({0.0F, -5.0F, 0.0F}); },
        [](Body3D& shelf, const auto&) { shelf.setFilter({.mask = 0}); },
        [](Body3D& shelf, const auto&) { shelf.setSensor(true); },
        [](Body3D& shelf, const std::shared_ptr<const CollisionShape3D>& small) { shelf.setShape(small); },
    };
    // clang-format on
    for (std::size_t index = 0; index < changes.size(); ++index) {
        PhysicsWorld3D world({}, backend);
        Body3D shelf = world.addBody({.type = Body3D::Type::Static, .shape = make(CollisionShape3D::Box{.size = {4.0F, 1.0F, 4.0F}})});
        const Body3D resting = world.addBody({.shape = crate, .position = {0.0F, 1.0F, 0.0F}});
        run(world, 120);
        shelf.setPosition(shelf.getPosition());
        ASSERT_FALSE(resting.isAwake());

        changes[index](shelf, ball);
        run(world, 30);
        EXPECT_LT(resting.getPosition().y, 0.9F) << "Change " << index << ".";
    }
}

TEST_F(PhysicsBody3DTest, ChangesItsTypeAndSleepsAndWakesOnRequest) {
    PhysicsWorld3D world({}, backend);
    addFloor(world);
    Body3D body = world.addBody({.type = Body3D::Type::Static, .shape = crate, .position = {0.0F, 3.0F, 0.0F}});
    run(world, 30);
    EXPECT_NEAR(body.getPosition().y, 3.0F, 1.0e-6F);

    body.setType(Body3D::Type::Dynamic);
    run(world, 240);
    expectResting(body.getPosition().y, 0.5F);
    EXPECT_FALSE(body.isAwake());

    body.setAwake(true);
    EXPECT_TRUE(body.isAwake());
    body.setSleepEnabled(false);
    run(world, 120);
    EXPECT_TRUE(body.isAwake());
    EXPECT_FALSE(body.isSleepEnabled());

    body.setType(Body3D::Type::Kinematic);
    const float start = body.getPosition().y;
    body.setLinearVelocity({0.0F, 1.0F, 0.0F});
    run(world, 60);
    EXPECT_NEAR(body.getPosition().y, start + 1.0F, 1.0e-3F);
}

TEST_F(PhysicsBody3DTest, CarriesWhatStandsOnAKinematicBodyThatMovesToItsTargets) {
    PhysicsWorld3D world({}, backend);
    Body3D platform = world.addBody({.type = Body3D::Type::Kinematic, .shape = make(CollisionShape3D::Box{.size = {4.0F, 0.5F, 4.0F}}), .friction = 1.0F});
    const Body3D rider = world.addBody({.shape = crate, .position = {0.0F, 0.75F, 0.0F}, .friction = 1.0F});
    run(world, 30);
    for (int step = 1; step <= 60; ++step) {
        platform.moveTo({.position = {static_cast<float>(step) * 0.02F, 0.0F, 0.0F}}, kStep);
        world.step(kStep);
    }

    EXPECT_NEAR(platform.getPosition().x, 1.2F, 1.0e-3F);
    EXPECT_NEAR(rider.getPosition().x, 1.2F, 0.1F);
    EXPECT_EQ(refusal<std::invalid_argument>([&] { platform.moveTo({}, 0.0F); }), "A 3D body moves to a transform over a time above zero seconds.");
}

// A die turns by its own inertia as a crate does, also one whose place is locked, such as a knob.
TEST_F(PhysicsBody3DTest, TurnsABodyOfAnySizeByItsOwnInertia) {
    PhysicsWorld3D world({.gravity = {}}, backend);
    for (const float size : {1.0F, 0.016F, 0.004F}) {
        SCOPED_TRACE(size);
        const std::shared_ptr<const CollisionShape3D> cube = make(CollisionShape3D::Box{.size = {size, size, size}});
        for (const bool held : {false, true}) {
            Body3D body = world.addBody({.shape = cube, .locks = {.x = held, .y = held, .z = held}, .angularDamping = 0.0F});
            const float inertia = body.getMass() * size * size / 6.0F;
            body.applyAngularImpulse({0.0F, 5.0F * inertia, 0.0F});
            world.step(kStep);
            EXPECT_NEAR(body.getAngularVelocity().y, 5.0F, 0.05F);
        }
    }
}

TEST_F(PhysicsBody3DTest, TeleportsAndReadsAndWritesManyTransformsAtOnce) {
    PhysicsWorld3D world({.gravity = {}}, backend);
    std::vector<Body3D> bodies;
    for (int index = 0; index < 3; ++index) {
        bodies.push_back(world.addBody({.shape = ball, .position = {static_cast<float>(index), 0.0F, 0.0F}}));
    }

    bodies[1].setTransform({.position = {0.0F, 9.0F, 0.0F}, .rotation = math::Quat::fromAxisAngle({0.0F, 1.0F, 0.0F}, 1.0F)});
    std::array<float, 21> values{};
    world.readTransforms(bodies, values);
    EXPECT_FLOAT_EQ(values[0], 0.0F);
    EXPECT_FLOAT_EQ(values[8], 9.0F);
    EXPECT_NEAR(values[11], std::sin(0.5F), 1.0e-5F);
    EXPECT_NEAR(values[13], std::cos(0.5F), 1.0e-5F);
    EXPECT_FLOAT_EQ(values[14], 2.0F);

    values[15] = 7.0F;
    values[20] = 2.0F;
    world.writeTransforms(bodies, values);
    EXPECT_FLOAT_EQ(bodies[2].getPosition().y, 7.0F);
    EXPECT_NEAR(bodies[2].getRotation().w, 1.0F, 1.0e-6F);

    values[0] = 1.0F;
    values[14] = 2.0e12F;
    EXPECT_EQ(refusal<std::invalid_argument>([&] { world.writeTransforms(bodies, values); }), "Body transforms take positions of finite numbers within a billion kilometers of the origin and rotations that are not zero.");
    EXPECT_FLOAT_EQ(bodies[0].getPosition().x, 0.0F);

    std::array<float, 20> shortValues{};
    EXPECT_EQ(refusal<std::invalid_argument>([&] { world.readTransforms(bodies, shortValues); }), "Body transforms take seven floats for each body.");
    PhysicsWorld3D other({}, backend);
    const std::vector<Body3D> foreign{other.addBody({.shape = ball})};
    EXPECT_EQ(refusal<std::invalid_argument>([&] { world.readTransforms(foreign, values); }), "Body transforms need live bodies of this world.");
    EXPECT_EQ(refusal<std::logic_error>([&] { world.readTransforms(bodies, values, 0.5F); }), "Only a 3D physics world made with \"interpolate\" blends the transforms of its bodies.");
}

TEST_F(PhysicsBody3DTest, BlendsTheTransformsOfMovingBodiesBetweenTheirLastTwoSteps) {
    PhysicsWorld3D world({.gravity = {}, .interpolate = true}, backend);
    Body3D moving = world.addBody({.shape = ball, .linearVelocity = {6.0F, 0.0F, 0.0F}, .linearDamping = 0.0F});
    const Body3D resting = world.addBody({.type = Body3D::Type::Static, .shape = ball, .position = {0.0F, 5.0F, 0.0F}});
    run(world, 2);
    const float before = 6.0F * kStep;
    const float after = 6.0F * kStep * 2.0F;
    EXPECT_NEAR(world.getInterpolatedTransform(moving, 0.0F).position.x, before, 1.0e-4F);
    EXPECT_NEAR(world.getInterpolatedTransform(moving, 0.5F).position.x, (before + after) * 0.5F, 1.0e-4F);
    EXPECT_NEAR(world.getInterpolatedTransform(resting, 0.5F).position.y, 5.0F, 1.0e-6F);

    moving.setPosition({20.0F, 0.0F, 0.0F});
    EXPECT_NEAR(world.getInterpolatedTransform(moving, 0.0F).position.x, 20.0F, 1.0e-6F);
}

TEST_F(PhysicsBody3DTest, DrawsABodyFromTheFirstStepThatMovesIt) {
    // Three frames show each step, so every frame draws the body a third of the way of a step farther, from the place where the body was added, teleported, slept or came back to with a saved state.
    PhysicsWorld3D world({.gravity = {}, .interpolate = true}, backend);
    Body3D body = world.addBody({.shape = ball, .position = {5.0F, 0.0F, 0.0F}, .linearVelocity = {40.0F, 0.0F, 0.0F}, .linearDamping = 0.0F});
    PhysicsWorld3D::State thrown;
    world.save(thrown);
    // clang-format off
    const auto expectEvenFrames = [&](float start) {
        for (int frame = 0; frame < 9; ++frame) {
            if (frame % 3 == 0) {
                world.step(kStep);
            }

            const float drawn = world.getInterpolatedTransform(body, static_cast<float>(frame % 3) / 3.0F).position.x;
            EXPECT_NEAR(drawn, start + 40.0F * kStep * static_cast<float>(frame) / 3.0F, 1.0e-3F) << "Frame " << frame;
        }
    };
    // clang-format on
    expectEvenFrames(5.0F);

    body.setPosition({-20.0F, 0.0F, 0.0F});
    expectEvenFrames(-20.0F);

    body.setLinearVelocity({});
    run(world, 120);
    ASSERT_FALSE(body.isAwake());
    const float rest = body.getPosition().x;
    body.setLinearVelocity({40.0F, 0.0F, 0.0F});
    expectEvenFrames(rest);

    world.restore(thrown);
    expectEvenFrames(5.0F);
}

TEST_F(PhysicsBody3DTest, RunsItsStepHooksAroundEachStep) {
    PhysicsWorld3D world({.gravity = {}}, backend);
    Body3D body = world.addBody({.shape = ball, .linearDamping = 0.0F});
    std::vector<std::string> calls;
    // clang-format off
    core::Connection before = world.addStepHook(PhysicsWorld3D::StepPhase::Before, [&](float) {
        calls.emplace_back("before");
        body.applyForce({body.getMass(), 0.0F, 0.0F});
    });
    // clang-format on
    world.addStepHook(PhysicsWorld3D::StepPhase::After, [&](float seconds) { calls.push_back(seconds > 0.0F ? "after" : "none"); });
    world.step(kStep);
    EXPECT_EQ(calls, (std::vector<std::string>{"before", "after"}));
    EXPECT_NEAR(body.getLinearVelocity().x, kStep, 1.0e-5F);

    before.disconnect();
    world.addStepHook(PhysicsWorld3D::StepPhase::Before, [&](float) { world.destroy(); });
    world.step(kStep);
    EXPECT_TRUE(world.isDestroyed());
    EXPECT_EQ(calls.size(), 2U);
}

TEST_F(PhysicsBody3DTest, RunsNoHookWhoseOwnerEnded) {
    PhysicsWorld3D world({}, backend);
    std::vector<std::string> calls;
    core::LifetimeSource owner;
    world.addStepHook(PhysicsWorld3D::StepPhase::Before, [&owner](float) { owner.end(); });
    world.addStepHook(PhysicsWorld3D::StepPhase::Before, [&calls](float) { calls.emplace_back("step"); }, owner.getLifetime());
    world.addOriginHook([&calls](math::Vec3) { calls.emplace_back("origin"); }, owner.getLifetime());
    world.addDestroyHook([&calls] { calls.emplace_back("end"); }, owner.getLifetime());

    // What starts to act on the world while it ends still hears the end.
    world.addDestroyHook([&world, &calls] { world.addDestroyHook([&calls] { calls.emplace_back("late end"); }); });

    world.step(kStep);
    world.shiftOrigin({8.0F, 0.0F, 0.0F});
    world.destroy();
    EXPECT_EQ(calls, (std::vector<std::string>{"late end"}));
}

TEST_F(PhysicsBody3DTest, TurnsItsHandlesInvalidOnceTheBodyOrItsWorldGoes) {
    auto world = std::make_unique<PhysicsWorld3D>(WorldSettings3D{}, backend);
    Body3D body = world->addBody({.shape = ball});
    const Body3D kept = world->addBody({.shape = ball});
    EXPECT_TRUE(body.isValid());
    body.remove();
    EXPECT_FALSE(body.isValid());
    EXPECT_EQ(refusal<std::logic_error>([&] { static_cast<void>(body.getPosition()); }), "The 3D physics body was removed.");

    const Body3D reused = world->addBody({.shape = ball});
    EXPECT_EQ(reused.getId() & 0x7FFFFFU, body.getId() & 0x7FFFFFU);
    EXPECT_FALSE(body.isValid());
    EXPECT_TRUE(reused.isValid());

    world->destroy();
    EXPECT_FALSE(kept.isValid());
    EXPECT_EQ(refusal<std::logic_error>([&] { static_cast<void>(kept.getPosition()); }), "The 3D physics world of the body was destroyed.");

    // A world made after the removed one may take its slot, and the handles of the old world stay invalid.
    world.reset();
    PhysicsWorld3D next({}, backend);
    const Body3D fresh = next.addBody({.shape = ball});
    EXPECT_FALSE(kept.isValid());
    EXPECT_TRUE(fresh.isValid());
}

TEST_F(PhysicsBody3DTest, GivesEachBodyItsOwnCopyOfAMutableCompound) {
    PhysicsWorld3D world({.gravity = {}}, backend);
    const std::shared_ptr<const CollisionShape3D> ship = make(CollisionShape3D::MutableCompound{.children = {{.shape = crate}}});
    Body3D first = world.addBody({.shape = ship});
    const Body3D second = world.addBody({.shape = ship, .position = {10.0F, 0.0F, 0.0F}});
    const float single = first.getMass();

    const std::size_t index = first.addChild({.shape = crate, .position = {2.0F, 0.0F, 0.0F}});
    EXPECT_EQ(index, 1U);
    EXPECT_EQ(first.getChildCount(), 2U);
    EXPECT_EQ(second.getChildCount(), 1U);
    EXPECT_NEAR(first.getMass(), 2.0F * single, 1.0F);
    EXPECT_NEAR(first.getWorldCenter().x, 1.0F, 1.0e-4F);
    EXPECT_NEAR(first.getPosition().x, 0.0F, 1.0e-4F);
    EXPECT_NEAR(first.getBounds().max.x, 2.5F, 0.01F);

    first.setChildTransform(1, {.position = {0.0F, 2.0F, 0.0F}});
    EXPECT_NEAR(first.getBounds().max.y, 2.5F, 0.01F);
    first.removeChild(0);
    EXPECT_EQ(first.getChildCount(), 1U);
    const CollisionShape3D::Geometry held = first.getShape()->getGeometry();
    ASSERT_TRUE(std::holds_alternative<CollisionShape3D::MutableCompound>(held));
    const std::vector<CollisionShape3D::Child>& children = std::get<CollisionShape3D::MutableCompound>(held).children;
    ASSERT_EQ(children.size(), 1U);
    EXPECT_EQ(children[0].shape, crate);
    EXPECT_EQ(children[0].position, (math::Vec3{0.0F, 2.0F, 0.0F}));
    EXPECT_EQ(std::get<CollisionShape3D::MutableCompound>(ship->getGeometry()).children.size(), 1U);
    EXPECT_EQ(refusal<std::logic_error>([&] { first.removeChild(0); }), "A dynamic 3D body keeps at least one child, since a body without a volume has no mass. Make the body static or kinematic first, or add another child before you remove this one.");
    EXPECT_EQ(refusal<std::out_of_range>([&] { first.setChildTransform(4, {}); }), "The 3D body has no child at the index 4.");

    const Body3D plain = world.addBody({.shape = crate});
    EXPECT_EQ(refusal<std::logic_error>([&] { static_cast<void>(plain.getChildCount()); }), "Only a 3D body whose shape is a mutable compound has children of its own.");
}

TEST_F(PhysicsBody3DTest, RefusesBodiesThatTheirShapeOrOptionsDoNotSuit) {
    PhysicsWorld3D world({}, backend);
    const std::shared_ptr<const CollisionShape3D> floor = make(CollisionShape3D::Mesh{.positions = {-5.0F, 0.0F, -5.0F, 5.0F, 0.0F, -5.0F, 0.0F, 0.0F, 5.0F}});
    EXPECT_EQ(refusal<std::invalid_argument>([&] { world.addBody({.shape = floor}); }), "A dynamic 3D body needs a shape with a volume, and a mesh has none. Make the body static or kinematic, or give it a convex hull or a compound of convex shapes.");
    EXPECT_EQ(refusal<std::invalid_argument>([&] { world.addBody({}); }), "A 3D body needs a shape.");
    EXPECT_EQ(refusal<std::invalid_argument>([&] { world.addBody({.shape = ball, .locks = {true, true, true, true, true, true}}); }), "A 3D body locked on every axis never moves. Make it static without locks, or leave one axis free.");
    EXPECT_EQ(refusal<std::invalid_argument>([&] { world.addBody({.type = Body3D::Type::Static, .shape = ball, .linearVelocity = {1.0F, 0.0F, 0.0F}}); }), "A static 3D body never moves, so it takes no velocity. Make it kinematic to move it.");
    EXPECT_EQ(refusal<std::invalid_argument>([&] { world.addBody({.shape = ball, .linearDamping = -1.0F}); }), "The linear damping of a 3D body must be a finite number of zero or more.");
    EXPECT_EQ(refusal<std::invalid_argument>([&] { world.addBody({.shape = ball, .rotation = {0.0F, 0.0F, 0.0F, 0.0F}}); }), "The rotation of a 3D body must be a rotation, a quaternion of length one.");
    EXPECT_EQ(refusal<std::invalid_argument>([&] { world.addBody({.shape = ball, .mass = 0.0F}); }), "The mass of a 3D body must be a number from 1e-9 to 1e15 kilograms.");

    Body3D ground = world.addBody({.type = Body3D::Type::Static, .shape = floor});
    EXPECT_EQ(ground.getMass(), 0.0F);
    EXPECT_EQ(refusal<std::invalid_argument>([&] { ground.setType(Body3D::Type::Dynamic); }), "A dynamic 3D body needs a shape with a volume, and a mesh has none. Make the body static or kinematic, or give it a convex hull or a compound of convex shapes.");
    EXPECT_EQ(refusal<std::logic_error>([&] { ground.applyForce({1.0F, 0.0F, 0.0F}); }), "Only a dynamic 3D body takes forces.");

    PhysicsWorld3D small({.maxBodies = 1}, backend);
    small.addBody({.shape = ball});
    EXPECT_EQ(refusal<std::length_error>([&] { small.addBody({.shape = ball}); }), "The 3D physics world holds \"maxBodies\" bodies already. Raise \"maxBodies\" in the \"physics3d\" section of \"haylen.json\" or in the options of the world, or destroy bodies it no longer needs.");
}

// A push that does not wake acts on an awake body without holding it awake, and leaves a sleeping body asleep.
TEST_F(PhysicsBody3DTest, PushesWithoutWakingWhenTheForceOrTorqueSaysSo) {
    PhysicsWorld3D world({}, backend);
    addFloor(world);
    Body3D resting = world.addBody({.shape = ball, .position = {0.0F, 0.25F, 0.0F}});
    for (int step = 0; step < 120; ++step) {
        resting.applyForce({0.0F, -5.0F, 0.0F}, std::nullopt, {.wake = false});
        world.step(kStep);
    }

    ASSERT_FALSE(resting.isAwake());
    resting.applyForce({50.0F, 0.0F, 0.0F}, std::nullopt, {.wake = false});
    resting.applyTorque({0.0F, 50.0F, 0.0F}, {.wake = false});
    world.step(kStep);
    EXPECT_FALSE(resting.isAwake());
    EXPECT_TRUE(resting.getLinearVelocity().isZero());

    resting.applyTorque({0.0F, 1.0F, 0.0F});
    EXPECT_TRUE(resting.isAwake());
}

// A pile of bodies that falls, hits the floor and topples rebuilds the trees of the broad phase in most of its steps, which reuse the memory the world reserved.
TEST_F(PhysicsBody3DTest, StepsAPileOfMovingBodiesWithHooksAndInterpolationWithoutAllocating) {
    PhysicsWorld3D world({.sleepEnabled = false, .interpolate = true}, backend);
    addFloor(world);
    std::vector<Body3D> bodies;
    std::vector<math::Vec3> starts;
    for (int index = 0; index < 40; ++index) {
        const math::Vec3 position{static_cast<float>(index % 5) * 1.2F - 2.4F, 1.0F + static_cast<float>(index / 5) * 1.5F, static_cast<float>(index % 3) * 0.3F};
        starts.push_back(position);
        bodies.push_back(world.addBody({.shape = index % 2 == 0 ? ball : crate, .position = position, .angularVelocity = {0.0F, 0.0F, 2.0F}}));
    }

    float pushed = 0.0F;
    world.addStepHook(PhysicsWorld3D::StepPhase::Before, [&](float seconds) { pushed += seconds; });
    std::vector<float> values(bodies.size() * PhysicsWorld3D::kTransformFloats);
    // clang-format off
    const auto drop = [&] {
        for (int step = 0; step < 180; ++step) {
            world.step(kStep);
            world.readTransforms(bodies, values, 0.5F);
            world.readTransforms(bodies, values);
        }
    };
    const auto reset = [&] {
        for (std::size_t index = 0; index < bodies.size(); ++index) {
            bodies[index].setPosition(starts[index]);
            bodies[index].setRotation({});
            bodies[index].setLinearVelocity({});
            bodies[index].setAngularVelocity({0.0F, 0.0F, 2.0F});
        }
    };
    // clang-format on

    // The contact events of the pile fill lists that only grow, so the measured drop repeats steps that the lists already held. The first drop holds the settling, and the second holds the step after a reset, which ends every contact of the settled pile at once.
    drop();
    reset();
    drop();
    reset();
    const test::AllocationTracker tracker;
    drop();

    EXPECT_EQ(tracker.getTotal(), 0U);
    EXPECT_GT(pushed, 0.0F);
    EXPECT_GT(world.getStats().activeBodies, 0);
}

} // namespace haylen::physics3d
