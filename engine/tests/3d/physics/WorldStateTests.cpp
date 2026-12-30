#include <gtest/gtest.h>

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "3d/physics/ContractBackend3D.hpp"
#include "3d/physics/LentBackend3D.hpp"
#include "3d/physics/jolt/Backend3D.hpp"
#include "haylen/3d/animation/Pose3D.hpp"
#include "haylen/3d/animation/Skeleton3D.hpp"
#include "haylen/3d/physics/Articulation3D.hpp"
#include "haylen/3d/physics/Boat3D.hpp"
#include "haylen/3d/physics/Character3D.hpp"
#include "haylen/3d/physics/ForceField3D.hpp"
#include "haylen/3d/physics/Grabber3D.hpp"
#include "haylen/3d/physics/Joint3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/physics/Ragdoll3D.hpp"
#include "haylen/3d/physics/RigidCharacter3D.hpp"
#include "haylen/3d/physics/SoftBody3D.hpp"
#include "haylen/3d/physics/SoftBodyShape3D.hpp"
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
        explicit Scene(const std::shared_ptr<jolt::Backend3D>& physics) : world({}, physics) {
            const auto box = [&physics](math::Vec3 size) { return physics->createShape({.geometry = CollisionShape3D::Box{.size = size}}); };
            world.addBody({.type = Body3D::Type::Static, .shape = box({40.0F, 1.0F, 40.0F}), .position = {0.0F, -0.5F, 0.0F}});
            for (int index = 0; index < 6; ++index) {
                crates.push_back(world.addBody({.shape = box({0.5F, 0.5F, 0.5F}), .position = {0.1F * static_cast<float>(index % 2), 0.4F + 0.6F * static_cast<float>(index), 0.0F}}));
            }

            Body3D door = world.addBody({.shape = box({1.0F, 2.0F, 0.1F}), .position = {3.0F, 1.0F, 0.0F}, .angularDamping = 0.0F});
            world.addJoint(Joint3D::Type::Hinge, door, std::nullopt, {.point = {2.5F, 1.0F, 0.0F}, .axis = {0.0F, 1.0F, 0.0F}, .normal = {1.0F, 0.0F, 0.0F}});
            door.setAngularVelocity({0.0F, 2.0F, 0.0F});
            const auto feet = physics->createShape({.geometry = CollisionShape3D::Capsule{.height = 1.2F, .radius = 0.3F}});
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

    // A yard whose parts move on every kind of setting that an app changes while a world runs: a crate that slides into a post, a crate at rest, a door on a hinge that its motor turns, a sign on six axes, a lamp on a cone, a tray of two boxes that falls, a flag, wind on a barrel, and a walker and a guard who walk against a low beam. Every body takes part in the hash, so a setting that a state left out shows in it.
    struct Yard {
        explicit Yard(const std::shared_ptr<Backend3D>& physics) : backend(physics), world({}, physics) {
            world.addBody({.type = Body3D::Type::Static, .shape = box({60.0F, 1.0F, 60.0F}), .position = {0.0F, -0.5F, 0.0F}, .friction = 0.6F});
            crate = world.addBody({.shape = box({0.5F, 0.5F, 0.5F}), .position = {-4.0F, 0.25F, 0.0F}, .linearVelocity = {6.0F, 0.0F, 0.0F}});
            post = world.addBody({.shape = box({0.5F, 1.0F, 0.5F}), .position = {-2.2F, 0.5F, 0.0F}});
            resting = world.addBody({.shape = box({0.6F, 0.6F, 0.6F}), .position = {-8.0F, 0.3F, 0.0F}, .sleepEnabled = false});
            barrel = world.addBody({.shape = box({0.5F, 0.5F, 0.5F}), .position = {18.0F, 0.25F, 0.0F}, .friction = 0.1F});

            door = world.addBody({.shape = box({1.0F, 2.0F, 0.1F}), .position = {3.0F, 1.2F, 0.0F}});
            hinge = world.addJoint(Joint3D::Type::Hinge, door, std::nullopt, {.point = {2.5F, 1.2F, 0.0F}, .axis = {0.0F, 1.0F, 0.0F}, .normal = {1.0F, 0.0F, 0.0F}, .motor = {.state = Joint3D::MotorState::Velocity, .targetVelocity = 2.0F}});

            Joint3D::Options hanging{.point = {6.0F, 3.0F, 0.0F}};
            for (const Joint3D::Axis axis : {Joint3D::Axis::X, Joint3D::Axis::Y, Joint3D::Axis::Z, Joint3D::Axis::RotationX, Joint3D::Axis::RotationY}) {
                hanging.axes[static_cast<std::size_t>(axis)].mode = Joint3D::AxisMode::Fixed;
            }

            const Body3D sign = world.addBody({.shape = box({0.4F, 0.4F, 0.4F}), .position = {6.0F, 2.0F, 0.0F}, .angularVelocity = {0.0F, 0.0F, 3.0F}});
            frame = world.addJoint(Joint3D::Type::SixDof, sign, std::nullopt, hanging);

            const Body3D lamp = world.addBody({.shape = box({0.4F, 0.4F, 0.4F}), .position = {9.0F, 2.0F, 0.0F}, .linearVelocity = {3.0F, 0.0F, 0.0F}});
            cone = world.addJoint(Joint3D::Type::Cone, lamp, std::nullopt, {.point = {9.0F, 3.0F, 0.0F}, .halfConeAngle = 1.0F});

            const CollisionShape3D::MutableCompound pair{.children = {{.shape = box({0.6F, 0.2F, 0.6F}), .position = {-0.5F, 0.0F, 0.0F}}, {.shape = box({0.6F, 0.2F, 0.6F}), .position = {0.5F, 0.0F, 0.0F}}}};
            tray = world.addBody({.shape = physics->createShape({.geometry = pair}), .position = {12.0F, 0.6F, 0.0F}});

            flag = world.addSoftBody({.shape = physics->createSoftBodyShape(SoftBodyShape3D::Settings::cloth({.columns = 5, .rows = 5, .pin = SoftBodyShape3D::Cloth::Pin::TopEdge})), .position = {15.0F, 3.0F, 0.0F}});
            wind = std::make_unique<ForceField3D>(world, ForceField3D::Options{.kind = ForceField3D::Kind::Directional, .position = {18.0F, 0.5F, 0.0F}, .radius = 6.0F, .strength = 8.0F, .direction = {1.0F, 0.0F, 0.0F}});

            for (const float z : {8.0F, 12.0F}) {
                world.addBody({.type = Body3D::Type::Static, .shape = box({0.4F, 0.4F, 2.0F}), .position = {1.0F, 1.2F, z}});
            }

            walker = std::make_unique<Character3D>(world, Character3D::Options{.shape = standing, .position = {0.0F, 0.62F, 8.0F}});
            walker->setVelocity({2.0F, 0.0F, 0.0F});
            guard = std::make_unique<RigidCharacter3D>(world, RigidCharacter3D::Options{.shape = standing, .position = {0.0F, 0.62F, 12.0F}, .friction = 0.0F});
            guard->setVelocity({2.0F, 0.0F, 0.0F});
        }

        [[nodiscard]] std::shared_ptr<const CollisionShape3D> make(CollisionShape3D::Geometry geometry) const {
            return backend->createShape({.geometry = std::move(geometry)});
        }
        [[nodiscard]] std::shared_ptr<const CollisionShape3D> box(math::Vec3 size) const {
            return make(CollisionShape3D::Box{.size = size});
        }

        void run(int steps) {
            PhysicsWorldState3DTest::run(world, steps);
        }

        std::shared_ptr<Backend3D> backend;
        PhysicsWorld3D world;
        std::shared_ptr<const CollisionShape3D> standing = make(CollisionShape3D::Capsule{.height = 1.2F, .radius = 0.3F});
        std::shared_ptr<const CollisionShape3D> crouched = make(CollisionShape3D::Capsule{.height = 0.8F, .radius = 0.3F});
        Body3D crate;
        Body3D post;
        Body3D resting;
        Body3D barrel;
        Body3D door;
        Body3D tray;
        Joint3D hinge;
        Joint3D frame;
        Joint3D cone;
        SoftBody3D flag;
        std::unique_ptr<ForceField3D> wind;
        std::unique_ptr<Character3D> walker;
        std::unique_ptr<RigidCharacter3D> guard;
    };

    // Something that the app does between a save and a restore, which has to show in the steps after it.
    struct Change {
        std::string_view name;
        std::function<void(Yard&)> apply;
    };

    static const std::vector<Change>& changes();

    // Saves the yard, plays on, goes back over each change and expects the steps after every restore to reach the hash that they reached after the save.
    static void goBackOverEveryChange(const std::shared_ptr<Backend3D>& physics) {
        constexpr int kChanged = 20;
        constexpr int kAhead = 40;
        Yard yard(physics);
        yard.run(10);
        WorldState3D state;
        yard.world.save(state);
        const std::uint64_t saved = yard.world.computeStateHash();
        yard.run(kChanged);
        const std::uint64_t unchanged = yard.world.computeStateHash();
        yard.run(kAhead - kChanged);
        const std::uint64_t ahead = yard.world.computeStateHash();

        for (const Change& change : changes()) {
            yard.world.restore(state);
            change.apply(yard);
            yard.run(kChanged);
            EXPECT_NE(yard.world.computeStateHash(), unchanged) << "Nothing followed from a change of " << change.name << ".";

            yard.world.restore(state);
            EXPECT_EQ(yard.world.computeStateHash(), saved) << "After a change of " << change.name << ".";
            yard.run(kAhead);
            EXPECT_EQ(yard.world.computeStateHash(), ahead) << "After a change of " << change.name << ".";
        }
    }

    template <typename Call> static std::string refusal(Call call) {
        try {
            call();
        } catch (const std::invalid_argument& error) {
            return error.what();
        }

        return {};
    }

    std::shared_ptr<jolt::Backend3D> backend = std::make_shared<jolt::Backend3D>();
};

const std::vector<PhysicsWorldState3DTest::Change>& PhysicsWorldState3DTest::changes() {
    // clang-format off
    static const std::vector<Change>& list = *new std::vector<Change>{
        {"the shape of a character", [](Yard& yard) { ASSERT_TRUE(yard.walker->switchShape(yard.crouched)); }},
        {"the shape of a rigid character", [](Yard& yard) { ASSERT_TRUE(yard.guard->switchShape(yard.crouched)); }},
        {"the shape of a body", [](Yard& yard) { yard.crate.setShape(yard.make(CollisionShape3D::Sphere{.radius = 0.25F})); }},
        {"the shape of a body at rest", [](Yard& yard) { yard.resting.setShape(yard.box({0.6F, 0.6F, 0.3F})); }},
        {"the shape of a body on a joint", [](Yard& yard) { yard.door.setShape(yard.make(CollisionShape3D::StaticCompound{.children = {{.shape = yard.box({1.0F, 2.0F, 0.1F}), .position = {0.4F, 0.0F, 0.0F}}}})); }},
        {"a child of a compound", [](Yard& yard) { yard.tray.setChildTransform(0, {.position = {-0.5F, 0.4F, 0.0F}}); }},
        {"the children of a compound", [](Yard& yard) { yard.tray.removeChild(1); }},
        {"a mass", [](Yard& yard) { yard.post.setMass(2000.0F); }},
        {"an inertia", [](Yard& yard) { yard.post.setInertia({900.0F, 900.0F, 900.0F}); }},
        {"a center of mass", [](Yard& yard) { yard.door.setCenterOfMass({0.3F, 0.4F, 0.0F}); }},
        {"a friction", [](Yard& yard) { yard.crate.setFriction(0.0F); }},
        {"a combine rule", [](Yard& yard) { yard.crate.setFrictionCombine(Body3D::CombineRule::Multiply); }},
        {"a restitution", [](Yard& yard) { yard.post.setRestitution(1.0F); }},
        {"a damping", [](Yard& yard) { yard.crate.setLinearDamping(4.0F); }},
        {"a gravity scale", [](Yard& yard) { yard.crate.setGravityScale(-0.5F); }},
        {"a filter", [](Yard& yard) { yard.post.setFilter({.mask = 0}); }},
        {"a sensor", [](Yard& yard) { yard.post.setSensor(true); }},
        {"a type", [](Yard& yard) { yard.post.setType(Body3D::Type::Static); }},
        {"a locked axis", [](Yard& yard) { yard.crate.setMotionLocks({.x = true}); }},
        {"a motor", [](Yard& yard) { yard.hinge.setMotor({.state = Joint3D::MotorState::Velocity, .targetVelocity = -3.0F}); }},
        {"the limits of a hinge", [](Yard& yard) { yard.hinge.setLimits(-0.4F, 0.4F); }},
        {"a joint that is off", [](Yard& yard) { yard.hinge.setEnabled(false); }},
        {"an axis of a joint", [](Yard& yard) { yard.frame.setAxis(Joint3D::Axis::RotationZ, {.mode = Joint3D::AxisMode::Limited, .lower = -0.6F, .upper = 0.6F, .friction = 5.0F}); }},
        {"the angle of a cone", [](Yard& yard) { yard.cone.setHalfConeAngle(0.1F); }},
        {"a pinned vertex", [](Yard& yard) { yard.flag.setPinned(0, false); }},
        {"a vertex on a body", [](Yard& yard) { yard.flag.attach(2, yard.crate); }},
        {"a setting of a soft body", [](Yard& yard) { yard.flag.setGravityScale(0.2F); }},
        {"a force field", [](Yard& yard) {
            ForceField3D::Options blowing = yard.wind->getOptions();
            blowing.strength = -8.0F;
            yard.wind->setOptions(blowing);
        }},
        {"what a character meets", [](Yard& yard) {
            Character3D::Options ghost = yard.walker->getOptions();
            ghost.mask = 0;
            yard.walker->setOptions(ghost);
        }},
        {"the gravity", [](Yard& yard) { yard.world.setGravity({0.0F, -2.0F, 0.0F}); }},
        {"the steps of the solver", [](Yard& yard) {
            yard.world.setVelocitySteps(2);
            yard.world.setPositionSteps(0);
        }},
        {"the contact rules", [](Yard& yard) { yard.world.setContactRules({.materials = {{.first = 1, .friction = 0.0F}}}); }},
    };
    // clang-format on
    return list;
}

// The players of a match with rollback go back over whatever happened in the steps that they play again, such as a player who crouched or a barrel that caught fire and lost its weight, so a state holds every setting of the world and not only where its bodies stand.
TEST_F(PhysicsWorldState3DTest, GoesBackOverEverythingThatTheAppChanges) {
    goBackOverEveryChange(backend);
}

// The world gives the shapes back and the backend everything else, so a backend that plugins reach through the contract goes back over the same changes.
TEST_F(PhysicsWorldState3DTest, GoesBackOverTheSameChangesThroughTheContractOfPlugins) {
    LentBackend3D lent(backend, nullptr);
    goBackOverEveryChange(std::make_shared<ContractBackend3D>(lent.getClient()));
}

// A shape that switched since the last step makes the next one find the contacts of its body again, so a state saved in between holds that the step still has to.
TEST_F(PhysicsWorldState3DTest, StepsTheSameWayFromAStateSavedRightAfterAShapeSwitched) {
    Yard yard(backend);
    yard.run(10);
    yard.resting.setShape(yard.box({0.6F, 0.6F, 0.3F}));
    ASSERT_TRUE(yard.walker->switchShape(yard.crouched));
    ASSERT_TRUE(yard.guard->switchShape(yard.crouched));
    WorldState3D state;
    yard.world.save(state);
    yard.run(40);
    const std::uint64_t ahead = yard.world.computeStateHash();

    yard.resting.setShape(yard.box({0.6F, 0.6F, 0.6F}));
    yard.world.restore(state);
    yard.run(40);
    EXPECT_EQ(yard.world.computeStateHash(), ahead);
}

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
    const Body3D lift = world.addBody({.shape = backend->createShape({.geometry = CollisionShape3D::Box{}})});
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
    const auto chassis = backend->createShape({.geometry = CollisionShape3D::Box{.size = {1.8F, 0.6F, 4.0F}}});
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
    const auto feet = backend->createShape({.geometry = CollisionShape3D::Capsule{.height = 1.2F, .radius = 0.3F}});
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
    const Body3D hull = world.addBody({.shape = backend->createShape({.geometry = CollisionShape3D::Box{.size = {2.0F, 1.0F, 5.0F}}, .density = 300.0F}), .position = {0.0F, 0.5F, 0.0F}});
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

    sea.remove();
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

// The players of a match compare the hashes of their worlds, so what one of them told a helper shows in the hash at once, before a step moves anything by it, and going back takes it out again.
TEST_F(PhysicsWorldState3DTest, HashesWhatTheAppToldTheHelpersOfTheWorld) {
    PhysicsWorld3D world({}, backend);
    const std::shared_ptr<const CollisionShape3D> box = backend->createShape({.geometry = CollisionShape3D::Box{.size = {1.0F, 0.5F, 2.0F}}});
    const std::shared_ptr<const CollisionShape3D> standing = backend->createShape({.geometry = CollisionShape3D::Capsule{.height = 1.2F, .radius = 0.3F}});
    const std::shared_ptr<const CollisionShape3D> crouched = backend->createShape({.geometry = CollisionShape3D::Capsule{.height = 0.8F, .radius = 0.3F}});
    ForceField3D sea(world, {.kind = ForceField3D::Kind::Buoyancy, .position = {0.0F, -5.0F, 0.0F}, .size = {40.0F, 10.0F, 40.0F}});
    Boat3D boat(world, sea, {.body = world.addBody({.shape = box})});
    Grabber3D hand(world, {});
    hand.grab(world.addBody({.shape = box, .position = {10.0F, 5.0F, 0.0F}}), {10.0F, 5.0F, 0.0F});
    Character3D walker(world, {.shape = standing, .position = {20.0F, 5.0F, 0.0F}});
    RigidCharacter3D guard(world, {.shape = standing, .position = {25.0F, 5.0F, 0.0F}});
    Articulation3D arm(world, {.links = {{.joint = Articulation3D::JointType::Revolute, .shape = box, .position = {30.0F, 5.0F, 0.0F}, .point = {30.0F, 5.0F, 1.0F}, .axis = {1.0F, 0.0F, 0.0F}, .stiffness = 10.0F}}});
    const auto skeleton = std::make_shared<const animation3d::Skeleton3D>(std::vector<animation3d::Skeleton3D::Bone>{{.name = "hip"}});
    Ragdoll3D ragdoll(world, {.skeleton = skeleton, .parts = {{.bone = "hip", .shape = box}}, .placement = {.position = {35.0F, 5.0F, 0.0F}}});
    ragdoll.setKinematic(true);

    WorldState3D state;
    world.save(state);
    const std::uint64_t saved = world.computeStateHash();

    // clang-format off
    const std::vector<std::pair<std::string_view, std::function<void()>>> orders{
        {"the input of a boat", [&] { boat.setInput({.forward = 1.0F}); }},
        {"the target of a grabber", [&] { hand.moveTo({10.0F, 6.0F, 0.0F}); }},
        {"the strength of a grabber", [&] { hand.setOptions({.strength = 5.0F}); }},
        {"the waves of a sea", [&] {
            ForceField3D::Options stormy = sea.getOptions();
            stormy.waves = math::GerstnerWaves3D({{.amplitude = 1.0F}});
            sea.setOptions(stormy);
        }},
        {"the step height of a character", [&] {
            Character3D::Options climbing = walker.getOptions();
            climbing.stepHeight = 0.1F;
            walker.setOptions(climbing);
        }},
        {"the shape of a character", [&] { ASSERT_TRUE(walker.switchShape(crouched)); }},
        {"the slope of a rigid character", [&] {
            RigidCharacter3D::Options careful = guard.getOptions();
            careful.maxSlopeAngle = 0.2F;
            guard.setOptions(careful);
        }},
        {"the target of an articulation", [&] { arm.setJointTarget(0, 0.5F); }},
        {"the pose that a ragdoll moves to", [&] { ragdoll.moveToPose(animation3d::Pose3D(skeleton), {.position = {36.0F, 5.0F, 0.0F}}, 0.5F); }},
    };
    // clang-format on

    for (const auto& [name, order] : orders) {
        order();
        EXPECT_NE(world.computeStateHash(), saved) << "The hash leaves out " << name << ".";

        world.restore(state);
        EXPECT_EQ(world.computeStateHash(), saved) << "After a change of " << name << ".";
    }
}

TEST_F(PhysicsWorldState3DTest, RefusesTheStateOfAWorldThatHoldsOtherBodiesAndStaysAsItWas) {
    Scene scene(backend);
    WorldState3D state;
    scene.world.save(state);
    scene.world.addBody({.shape = backend->createShape({.geometry = CollisionShape3D::Sphere{.radius = 0.2F}}), .position = {5.0F, 3.0F, 0.0F}});
    scene.run(5);
    const std::uint64_t now = scene.world.computeStateHash();

    EXPECT_EQ(refusal([&] { scene.world.restore(state); }), "The state of the 3D physics world was saved from a world that holds other bodies, soft bodies or joints, or other characters, vehicles, boats, articulations, ragdolls, chains, grabbers or force fields. Restore it into a world that holds the same ones, made in the same order.");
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
