#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "3d/physics/jolt/Backend3D.hpp"
#include "haylen/3d/physics/Boat3D.hpp"
#include "haylen/3d/physics/Character3D.hpp"
#include "haylen/3d/physics/ForceField3D.hpp"
#include "haylen/3d/physics/Joint3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/physics/WheeledVehicle3D.hpp"
#include "haylen/3d/physics/WorldState3D.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/FrameQueue.hpp"
#include "haylen/core/Snapshots.hpp"
#include "haylen/core/StatePart.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/math/GerstnerWaves3D.hpp"

namespace haylen::physics3d {

class PhysicsWorldState3DTest : public ::testing::Test {
  protected:
    static constexpr float kStep = 1.0F / 60.0F;

    static void run(PhysicsWorld3D& world, int steps) {
        for (int step = 0; step < steps; ++step) {
            world.step(kStep);
        }
    }

    // A world of a floor, a pile of crates that falls and settles, a door on a hinge and a character that walks into the pile, which every test builds in the same order.
    struct Scene {
        explicit Scene(jolt::Backend3D& physics) : world({}, physics) {
            const auto box = [&physics](math::Vec3 size) { return physics.createShape({.geometry = CollisionShape3D::Box{.size = size}}); };
            world.addBody({.type = Body3D::Type::Static, .shape = box({40.0F, 1.0F, 40.0F}), .position = {0.0F, -0.5F, 0.0F}});
            for (int index = 0; index < 6; ++index) {
                crates.push_back(world.addBody({.shape = box({0.5F, 0.5F, 0.5F}), .position = {0.1F * static_cast<float>(index % 2), 0.4F + 0.6F * static_cast<float>(index), 0.0F}}));
            }

            Body3D door = world.addBody({.shape = box({1.0F, 2.0F, 0.1F}), .position = {3.0F, 1.0F, 0.0F}, .angularDamping = 0.0F});
            world.addJoint(Joint3D::Type::Hinge, door, std::nullopt, {.point = {2.5F, 1.0F, 0.0F}, .axis = {0.0F, 1.0F, 0.0F}, .normal = {1.0F, 0.0F, 0.0F}});
            door.setAngularVelocity({0.0F, 2.0F, 0.0F});
            const auto feet = physics.createShape({.geometry = CollisionShape3D::Capsule{.height = 1.2F, .radius = 0.3F}});
            character = std::make_unique<Character3D>(world, Character3D::Options{.shape = feet, .position = {-3.0F, 1.0F, 0.0F}});
            character->setVelocity({1.5F, 0.0F, 0.0F});
        }

        void run(int steps) {
            PhysicsWorldState3DTest::run(world, steps);
        }

        PhysicsWorld3D world;
        std::vector<Body3D> crates;
        std::unique_ptr<Character3D> character;
    };

    template <typename Call> static std::string refusal(Call call) {
        try {
            call();
        } catch (const std::invalid_argument& error) {
            return error.what();
        }

        return {};
    }

    jolt::Backend3D backend;
};

TEST_F(PhysicsWorldState3DTest, StepsFromARestoredStateToTheSameHashBitForBit) {
    Scene scene(backend);
    scene.run(30);
    WorldState3D state;
    scene.world.save(state);
    const std::uint64_t saved = scene.world.computeStateHash();

    scene.run(90);
    const std::uint64_t ahead = scene.world.computeStateHash();
    const math::Vec3 top = scene.crates.back().getPosition();
    const math::Vec3 walker = scene.character->getTransform().position;

    scene.world.restore(state);
    EXPECT_EQ(scene.world.computeStateHash(), saved);
    scene.run(90);
    EXPECT_EQ(scene.world.computeStateHash(), ahead);
    EXPECT_EQ(scene.crates.back().getPosition().y, top.y);
    EXPECT_EQ(scene.character->getTransform().position.x, walker.x);
}

// A player who reverses a motor after the save finds it driving as it drove once the world goes back, in what the joint tells and in where it takes the body.
TEST_F(PhysicsWorldState3DTest, TakesTheMotorsOfJointsBack) {
    PhysicsWorld3D world({.gravity = {}}, backend);
    const Body3D lift = world.addBody({.shape = backend.createShape({.geometry = CollisionShape3D::Box{}})});
    const Joint3D::Motor up{.state = Joint3D::MotorState::Velocity, .targetVelocity = 1.0F, .maxForce = 1.0e6F};
    Joint3D rail = world.addJoint(Joint3D::Type::Slider, lift, std::nullopt, {.axis = {0.0F, 1.0F, 0.0F}, .normal = {1.0F, 0.0F, 0.0F}, .lower = -5.0F, .upper = 5.0F, .motor = up});
    world.step(kStep);
    WorldState3D state;
    world.save(state);
    const std::uint64_t saved = world.computeStateHash();

    rail.setMotor({.state = Joint3D::MotorState::Velocity, .targetVelocity = -1.0F, .maxForce = 0.5F});
    world.step(kStep);
    world.restore(state);
    EXPECT_EQ(world.computeStateHash(), saved);
    EXPECT_EQ(rail.getMotor().targetVelocity, 1.0F);
    run(world, 60);
    EXPECT_NEAR(rail.getPosition(), 1.0F, 0.05F);
}

// The steered wheels ease toward the input over several steps, so a car that goes back into the middle of a turn steers on from there and rides the way it rode, and tells the input of that moment.
TEST_F(PhysicsWorldState3DTest, TakesTheSteeringAndTheInputsOfVehiclesBack) {
    Scene scene(backend);
    const auto chassis = backend.createShape({.geometry = CollisionShape3D::Box{.size = {1.8F, 0.6F, 4.0F}}});
    WheeledVehicle3D::Options options{.shape = chassis, .position = {8.0F, 1.0F, 8.0F}, .centerOfMass = math::Vec3{0.0F, -0.3F, 0.0F}};
    for (const math::Vec3 position : {math::Vec3{-0.9F, -0.3F, -1.4F}, math::Vec3{0.9F, -0.3F, -1.4F}, math::Vec3{-0.9F, -0.3F, 1.4F}, math::Vec3{0.9F, -0.3F, 1.4F}}) {
        options.wheels.push_back({.position = position, .maxSteerAngle = position.z < 0.0F ? 0.5F : 0.0F});
    }

    options.differentials.push_back({.leftWheel = 0, .rightWheel = 1});
    WheeledVehicle3D car(scene.world, options);
    scene.run(60);
    car.setInput({.forward = 1.0F, .right = 1.0F});
    scene.run(3);
    const float steering = car.getSteering();
    ASSERT_GT(steering, 0.0F);
    ASSERT_LT(steering, 0.9F);
    WorldState3D state;
    scene.world.save(state);
    scene.run(60);
    const std::uint64_t ahead = scene.world.computeStateHash();

    car.setInput({.forward = 0.5F, .right = -1.0F, .brake = 0.5F});
    scene.run(30);
    scene.world.restore(state);
    EXPECT_EQ(car.getSteering(), steering);
    EXPECT_EQ(car.getInput().right, 1.0F);
    EXPECT_EQ(car.getInput().brake, 0.0F);
    scene.run(60);
    EXPECT_EQ(scene.world.computeStateHash(), ahead);
}

// The players of a match compare hashes to find where their worlds part, also when only a character went another way, and a rigid character that jumped since the save stands again after the restore, so it can jump at once.
TEST_F(PhysicsWorldState3DTest, KnowsTheCharactersOfTheWorld) {
    Scene scene(backend);
    const auto feet = backend.createShape({.geometry = CollisionShape3D::Capsule{.height = 1.2F, .radius = 0.3F}});
    RigidCharacter3D jumper(scene.world, {.shape = feet, .position = {-6.0F, 0.65F, 0.0F}});
    scene.run(30);
    ASSERT_TRUE(jumper.isOnGround());
    WorldState3D state;
    scene.world.save(state);
    const std::uint64_t saved = scene.world.computeStateHash();

    scene.character->setVelocity({0.0F, 0.0F, 1.0F});
    EXPECT_NE(scene.world.computeStateHash(), saved);
    jumper.setVelocity({0.0F, 5.0F, 0.0F});
    scene.run(10);
    ASSERT_FALSE(jumper.isOnGround());

    scene.world.restore(state);
    EXPECT_TRUE(jumper.isOnGround());
    EXPECT_EQ(scene.world.computeStateHash(), saved);
}

// The waves of a sea go back with the boat on them, so a match on the water steps again to the hashes it had, and a world that lost its sea since the save refuses the state.
TEST_F(PhysicsWorldState3DTest, TakesTheWavesUnderABoatBack) {
    PhysicsWorld3D world({}, backend);
    ForceField3D sea(world, {.kind = ForceField3D::Kind::Buoyancy, .position = {0.0F, -5.0F, 0.0F}, .size = {60.0F, 10.0F, 60.0F}, .linearDrag = 0.5F, .waves = math::GerstnerWaves3D({{.wavelength = 12.0F, .amplitude = 0.4F}})});
    const Body3D hull = world.addBody({.shape = backend.createShape({.geometry = CollisionShape3D::Box{.size = {2.0F, 1.0F, 5.0F}}, .density = 300.0F}), .position = {0.0F, 0.5F, 0.0F}});
    Boat3D boat(world, sea, {.body = hull, .thrustPoint = {0.0F, -0.4F, 2.4F}, .maxThrust = 12000.0F});
    boat.setInput({.forward = 0.8F, .right = 0.2F});

    run(world, 60);
    WorldState3D state;
    world.save(state);
    const std::uint64_t saved = world.computeStateHash();
    run(world, 90);
    const std::uint64_t ahead = world.computeStateHash();

    world.restore(state);
    EXPECT_EQ(world.computeStateHash(), saved);
    run(world, 90);
    EXPECT_EQ(world.computeStateHash(), ahead);

    sea.destroy();
    EXPECT_THROW(world.restore(state), std::invalid_argument);
}

// A command that reaches a world of the snapshots late, such as the push of a player whose message took three steps, makes it go back to the step before the command and play the steps again, which reach every hash of a world that had the command in time.
TEST_F(PhysicsWorldState3DTest, ReplaysALateCommandFromTheSnapshotsToTheHashesOfAWorldThatHadItInTime) {
    core::TypeRegistry types;
    types.add<core::Snapshots::ResimulationChanged>();
    core::FrameQueue queue;
    core::EventBus events(types, queue);
    core::Snapshots snapshots(events);
    Scene late(backend);
    core::StatePart<PhysicsWorld3D> part(late.world);
    snapshots.add("physics3d", part.getClient());
    Scene timely(backend);

    constexpr std::uint64_t kCommandStep = 20;
    constexpr std::uint64_t kArrivalStep = 23;
    constexpr std::uint64_t kLastStep = 60;
    const math::Vec3 push{0.0F, 0.0F, 4.0F};
    std::vector<std::uint64_t> expected;
    for (std::uint64_t step = 0; step < kLastStep; ++step) {
        if (step == kCommandStep) {
            timely.crates.back().applyImpulse(push);
        }

        timely.run(1);
        expected.push_back(timely.world.computeStateHash());
    }

    for (std::uint64_t step = 0; step < kArrivalStep; ++step) {
        snapshots.save(step);
        late.run(1);
    }

    snapshots.restore(kCommandStep);
    snapshots.setResimulating(true);
    for (std::uint64_t step = kCommandStep; step < kLastStep; ++step) {
        if (step == kArrivalStep) {
            snapshots.setResimulating(false);
        }

        if (step == kCommandStep) {
            late.crates.back().applyImpulse(push);
        }

        snapshots.save(step);
        late.run(1);
        EXPECT_EQ(late.world.computeStateHash(), expected[step]) << "Step " << step << ".";
    }

    snapshots.discard(kLastStep);
    EXPECT_FALSE(snapshots.hasStep(kCommandStep));
}

TEST_F(PhysicsWorldState3DTest, RestoresIntoAnotherWorldBuiltInTheSameOrder) {
    Scene first(backend);
    Scene second(backend);
    first.run(45);
    WorldState3D state;
    first.world.save(state);

    second.world.restore(state);
    EXPECT_EQ(second.world.computeStateHash(), first.world.computeStateHash());
    first.run(60);
    second.run(60);
    EXPECT_EQ(second.world.computeStateHash(), first.world.computeStateHash());
    EXPECT_EQ(second.character->getTransform().position.x, first.character->getTransform().position.x);
}

// A player picks one crate up and drops another between the save and the restore of a rollback, which gives both back as they were.
TEST_F(PhysicsWorldState3DTest, TakesBodiesThatEnteredOrLeftTheSimulationSinceTheSaveBack) {
    Scene scene(backend);
    Body3D& stored = scene.crates.front();
    Body3D& loose = scene.crates.back();
    stored.setEnabled(false);
    scene.run(5);
    const math::Vec3 place = stored.getPosition();
    WorldState3D state;
    scene.world.save(state);
    const std::uint64_t saved = scene.world.computeStateHash();
    scene.run(30);
    const std::uint64_t ahead = scene.world.computeStateHash();

    stored.setPosition({6.0F, 4.0F, 0.0F});
    stored.setEnabled(true);
    loose.setEnabled(false);
    scene.run(10);
    scene.world.restore(state);
    EXPECT_FALSE(stored.isEnabled());
    EXPECT_TRUE(loose.isEnabled());
    EXPECT_EQ(stored.getPosition(), place);
    EXPECT_EQ(scene.world.computeStateHash(), saved);
    scene.run(30);
    EXPECT_EQ(scene.world.computeStateHash(), ahead);
}

TEST_F(PhysicsWorldState3DTest, RefusesTheStateOfAWorldThatHoldsOtherBodiesAndStaysAsItWas) {
    Scene scene(backend);
    WorldState3D state;
    scene.world.save(state);
    scene.world.addBody({.shape = backend.createShape({.geometry = CollisionShape3D::Sphere{.radius = 0.2F}}), .position = {5.0F, 3.0F, 0.0F}});
    scene.run(5);
    const std::uint64_t now = scene.world.computeStateHash();

    EXPECT_EQ(refusal([&] { scene.world.restore(state); }), "The state of the 3D physics world was saved from a world that holds other bodies, soft bodies, joints, vehicles, characters, articulations or force fields. Restore it into a world that holds the same ones, made in the same order.");
    EXPECT_EQ(scene.world.computeStateHash(), now);
}

TEST_F(PhysicsWorldState3DTest, RefusesAStateThatNoWorldSavedAndStaysAsItWas) {
    Scene scene(backend);
    scene.run(10);
    const std::uint64_t now = scene.world.computeStateHash();

    EXPECT_EQ(refusal([&] { scene.world.restore(WorldState3D{}); }), "No 3D physics world saved into this state. Save it with \"save\" before restoring it.");
    EXPECT_EQ(scene.world.computeStateHash(), now);
}

TEST_F(PhysicsWorldState3DTest, EndsSavesAndRestoresOnceDestroyed) {
    Scene scene(backend);
    WorldState3D state;
    scene.world.save(state);
    scene.character.reset();
    scene.world.destroy();
    EXPECT_THROW(scene.world.save(state), std::logic_error);
    EXPECT_THROW(scene.world.restore(state), std::logic_error);
}

} // namespace haylen::physics3d
