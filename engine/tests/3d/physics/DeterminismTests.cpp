#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <optional>

#include "3d/physics/jolt/Backend3D.hpp"
#include "haylen/3d/physics/Articulation3D.hpp"
#include "haylen/3d/physics/Boat3D.hpp"
#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/3d/physics/ForceField3D.hpp"
#include "haylen/3d/physics/Joint3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/physics/WheeledVehicle3D.hpp"
#include "haylen/math/GerstnerWaves3D.hpp"
#include "haylen/math/Quat.hpp"

namespace haylen::physics3d {

// One scene of stacks, joints, a car and a boat on waves, and one of articulations, each step to one state hash on every platform and compiler, the hashes that this test holds. The GPU tests build this file too, so the web and Android check it as well. A platform that reaches another hash breaks the rollback of games between its players and the others, so a mismatch is a defect of the engine.
class PhysicsDeterminism3DTest : public ::testing::Test {
  protected:
    static constexpr float kStep = 1.0F / 60.0F;
    static constexpr int kSteps = 300;
    static constexpr std::uint64_t kGoldenHash = 0xB14A03EB023ABB4DULL;
    static constexpr std::uint64_t kArticulationHash = 0xADC812FB95BD373CULL;

    [[nodiscard]] std::shared_ptr<const CollisionShape3D> make(CollisionShape3D::Geometry geometry, float density = 1000.0F) const {
        return backend.createShape({.geometry = std::move(geometry), .density = density});
    }

    // Three stacks of crates on the ground, which topple into each other as the car hits them.
    void addStacks(PhysicsWorld3D& world) const {
        const std::shared_ptr<const CollisionShape3D> crate = make(CollisionShape3D::Box{.size = {0.8F, 0.8F, 0.8F}}, 300.0F);
        for (int stack = 0; stack < 3; ++stack) {
            for (int level = 0; level < 6; ++level) {
                const float x = -2.0F + 2.0F * static_cast<float>(stack);
                const float turn = 0.1F * static_cast<float>(level);
                world.addBody({.shape = crate, .position = {x, 0.4F + 0.8F * static_cast<float>(level), -12.0F}, .rotation = math::Quat::fromAxisAngle({0.0F, 1.0F, 0.0F}, turn)});
            }
        }
    }

    // A chain of links that hangs from a beam and swings, and a door on a hinge whose motor turns it.
    void addJoints(PhysicsWorld3D& world) const {
        const std::shared_ptr<const CollisionShape3D> link = make(CollisionShape3D::Capsule{.height = 0.4F, .radius = 0.1F});
        std::optional<Body3D> previous;
        for (int index = 0; index < 8; ++index) {
            const float x = 8.0F + 0.6F * static_cast<float>(index);
            const Body3D body = world.addBody({.shape = link, .position = {x, 6.0F, 0.0F}, .rotation = math::Quat::fromAxisAngle({0.0F, 0.0F, 1.0F}, 1.5707964F)});
            world.addJoint(Joint3D::Type::Point, body, previous, {.point = {x - 0.3F, 6.0F, 0.0F}});
            previous = body;
        }

        const Body3D door = world.addBody({.shape = make(CollisionShape3D::Box{.size = {1.0F, 2.0F, 0.1F}}), .position = {-8.0F, 1.2F, 0.0F}});
        world.addJoint(Joint3D::Type::Hinge, door, std::nullopt, {.point = {-8.5F, 1.2F, 0.0F}, .axis = {0.0F, 1.0F, 0.0F}, .normal = {1.0F, 0.0F, 0.0F}, .motor = {.state = Joint3D::MotorState::Velocity, .targetVelocity = 2.0F}});
    }

    // A car of four wheels that faces negative z, drives its front wheels and steers them.
    [[nodiscard]] WheeledVehicle3D::Options car() const {
        WheeledVehicle3D::Options options{.shape = make(CollisionShape3D::Box{.size = {1.8F, 0.6F, 4.0F}}), .position = {0.0F, 1.0F, 0.0F}, .centerOfMass = math::Vec3{0.0F, -0.3F, 0.0F}};
        for (const math::Vec3 position : {math::Vec3{-0.9F, -0.3F, -1.4F}, math::Vec3{0.9F, -0.3F, -1.4F}, math::Vec3{-0.9F, -0.3F, 1.4F}, math::Vec3{0.9F, -0.3F, 1.4F}}) {
            options.wheels.push_back({.position = position, .maxSteerAngle = position.z < 0.0F ? 0.5F : 0.0F});
        }

        options.differentials.push_back({.leftWheel = 0, .rightWheel = 1});
        options.antiRollBars = {{.leftWheel = 0, .rightWheel = 1}, {.leftWheel = 2, .rightWheel = 3}};
        return options;
    }

    // Sea with two waves beside the ground, whose surface rests at a height of zero.
    [[nodiscard]] static ForceField3D::Options sea() {
        ForceField3D::Options options{.kind = ForceField3D::Kind::Buoyancy, .position = {80.0F, -5.0F, 0.0F}, .size = {60.0F, 10.0F, 60.0F}, .linearDrag = 0.5F, .angularDrag = 0.05F};
        options.waves = math::GerstnerWaves3D({{.direction = {1.0F, 0.0F}, .wavelength = 18.0F, .amplitude = 0.5F, .steepness = 0.3F}, {.direction = {0.6F, 0.8F}, .wavelength = 7.0F, .amplitude = 0.2F, .steepness = 0.4F}});
        return options;
    }

    // Builds the scene, drives the car and the boat with fixed inputs and returns the state hash after the last step.
    [[nodiscard]] std::uint64_t run() {
        PhysicsWorld3D world({}, backend);
        world.addBody({.type = Body3D::Type::Static, .shape = make(CollisionShape3D::Box{.size = {60.0F, 1.0F, 60.0F}}), .position = {0.0F, -0.5F, 0.0F}, .friction = 1.0F});
        addStacks(world);
        addJoints(world);
        WheeledVehicle3D vehicle(world, car());
        ForceField3D water(world, sea());
        const Body3D hull = world.addBody({.shape = make(CollisionShape3D::Box{.size = {2.0F, 1.0F, 5.0F}}, 300.0F), .position = {80.0F, 0.5F, 0.0F}});
        Boat3D boat(world, water, {.body = hull, .thrustPoint = {0.0F, -0.4F, 2.4F}, .maxThrust = 12000.0F});

        for (int step = 0; step < kSteps; ++step) {
            const float turn = step < kSteps / 2 ? 0.0F : 0.4F;
            vehicle.setInput({.forward = step < 30 ? 0.0F : 1.0F, .right = turn});
            boat.setInput({.forward = 0.8F, .right = turn});
            world.step(kStep);
        }

        return world.computeStateHash();
    }

    // A ragdoll on a free root that falls on the ground, and an arm on the hinge of a crate that its spring swings, which drags the crate along.
    [[nodiscard]] std::uint64_t runArticulations() {
        PhysicsWorld3D world({}, backend);
        world.addBody({.type = Body3D::Type::Static, .shape = make(CollisionShape3D::Box{.size = {40.0F, 1.0F, 40.0F}}), .position = {0.0F, -0.5F, 0.0F}, .friction = 0.8F});
        const math::Vec3 up{0.0F, 1.0F, 0.0F};
        Articulation3D::Options body;
        body.links.push_back({.joint = Articulation3D::JointType::Free, .shape = make(CollisionShape3D::Box{.size = {0.3F, 0.2F, 0.2F}}), .position = {0.0F, 2.0F, 0.0F}, .rotation = math::Quat::fromAxisAngle({0.0F, 0.0F, 1.0F}, 0.3F), .mass = 10.0F});
        body.links.push_back({.parent = 0, .shape = make(CollisionShape3D::Box{.size = {0.32F, 0.35F, 0.2F}}), .position = {0.0F, 2.3F, 0.0F}, .mass = 15.0F, .point = {0.0F, 2.1F, 0.0F}, .axis = up, .lower = -0.4F, .upper = 0.4F, .swingLimit = 0.5F, .damping = 2.0F});
        for (const float side : {-0.1F, 0.1F}) {
            body.links.push_back({.parent = 0, .shape = make(CollisionShape3D::Capsule{.height = 0.6F, .radius = 0.07F}), .position = {side, 1.5F, 0.0F}, .mass = 8.0F, .point = {side, 1.9F, 0.0F}, .axis = up, .lower = -0.3F, .upper = 0.3F, .swingLimit = 1.0F, .damping = 2.0F});
        }

        Articulation3D ragdoll(world, body);
        const Body3D crate = world.addBody({.shape = make(CollisionShape3D::Box{.size = {1.0F, 1.0F, 1.0F}}, 200.0F), .position = {6.0F, 0.5F, 0.0F}});
        Articulation3D arm(world, {.links = {{.joint = Articulation3D::JointType::Revolute, .shape = make(CollisionShape3D::Box{.size = {1.6F, 0.15F, 0.15F}}), .position = {6.0F, 1.2F, 0.8F}, .rotation = math::Quat::fromAxisAngle(up, 1.5707964F), .mass = 30.0F, .point = {6.0F, 1.2F, 0.0F}, .axis = up, .damping = 20.0F, .stiffness = 600.0F}}, .parent = crate});
        for (int step = 0; step < kSteps; ++step) {
            if (step % 60 == 0) {
                arm.setJointTarget(0, step % 120 == 0 ? 1.2F : -1.2F);
            }

            world.step(kStep);
        }

        return world.computeStateHash();
    }

    jolt::Backend3D backend;
};

TEST_F(PhysicsDeterminism3DTest, StepsAFixedSceneToTheSameHashOnEveryPlatform) {
    const std::uint64_t hash = run();
    EXPECT_EQ(hash, run());
    EXPECT_EQ(hash, kGoldenHash) << std::hex << hash;
}

TEST_F(PhysicsDeterminism3DTest, StepsASceneOfArticulationsToTheSameHashOnEveryPlatform) {
    const std::uint64_t hash = runArticulations();
    EXPECT_EQ(hash, runArticulations());
    EXPECT_EQ(hash, kArticulationHash) << std::hex << hash;
}

} // namespace haylen::physics3d
