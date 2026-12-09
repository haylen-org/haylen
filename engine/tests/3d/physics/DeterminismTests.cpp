#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <optional>

#include "3d/physics/jolt/Backend.hpp"
#include "haylen/3d/physics/Boat3D.hpp"
#include "haylen/3d/physics/Body.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/3d/physics/ForceField3D.hpp"
#include "haylen/3d/physics/Joint.hpp"
#include "haylen/3d/physics/WheeledVehicle3D.hpp"
#include "haylen/3d/physics/World.hpp"
#include "haylen/math/GerstnerWaves3D.hpp"
#include "haylen/math/Quat.hpp"

namespace haylen::physics3d {

// One scene of stacks, joints, a car and a boat on waves steps to one state hash on every platform and compiler, the hash that this test holds. The GPU tests build this file too, so the web and Android check it as well. A platform that reaches another hash breaks the rollback of games between its players and the others, so a mismatch is a defect of the engine.
class PhysicsDeterminism3DTest : public ::testing::Test {
  protected:
    static constexpr float kStep = 1.0F / 60.0F;
    static constexpr int kSteps = 300;
    static constexpr std::uint64_t kGoldenHash = 0x9FED4C4DBAAF446FULL;

    [[nodiscard]] std::shared_ptr<const CollisionShape3D> make(CollisionShape3D::Geometry geometry, float density = 1000.0F) const {
        return backend.createShape({.geometry = std::move(geometry), .density = density});
    }

    // Three stacks of crates on the ground, which topple into each other as the car hits them.
    void addStacks(World& world) const {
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
    void addJoints(World& world) const {
        const std::shared_ptr<const CollisionShape3D> link = make(CollisionShape3D::Capsule{.height = 0.4F, .radius = 0.1F});
        std::optional<Body> previous;
        for (int index = 0; index < 8; ++index) {
            const float x = 8.0F + 0.6F * static_cast<float>(index);
            const Body body = world.addBody({.shape = link, .position = {x, 6.0F, 0.0F}, .rotation = math::Quat::fromAxisAngle({0.0F, 0.0F, 1.0F}, 1.5707964F)});
            world.addJoint(Joint::Type::Point, body, previous, {.point = {x - 0.3F, 6.0F, 0.0F}});
            previous = body;
        }

        const Body door = world.addBody({.shape = make(CollisionShape3D::Box{.size = {1.0F, 2.0F, 0.1F}}), .position = {-8.0F, 1.2F, 0.0F}});
        world.addJoint(Joint::Type::Hinge, door, std::nullopt, {.point = {-8.5F, 1.2F, 0.0F}, .axis = {0.0F, 1.0F, 0.0F}, .normal = {1.0F, 0.0F, 0.0F}, .motor = {.state = Joint::MotorState::Velocity, .targetVelocity = 2.0F}});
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
        World world({}, backend);
        world.addBody({.type = Body::Type::Static, .shape = make(CollisionShape3D::Box{.size = {60.0F, 1.0F, 60.0F}}), .position = {0.0F, -0.5F, 0.0F}, .friction = 1.0F});
        addStacks(world);
        addJoints(world);
        WheeledVehicle3D vehicle(world, car());
        ForceField3D water(world, sea());
        const Body hull = world.addBody({.shape = make(CollisionShape3D::Box{.size = {2.0F, 1.0F, 5.0F}}, 300.0F), .position = {80.0F, 0.5F, 0.0F}});
        Boat3D boat(world, water, {.body = hull, .thrustPoint = {0.0F, -0.4F, 2.4F}, .maxThrust = 12000.0F});

        for (int step = 0; step < kSteps; ++step) {
            const float turn = step < kSteps / 2 ? 0.0F : 0.4F;
            vehicle.setInput({.forward = step < 30 ? 0.0F : 1.0F, .right = turn});
            boat.setInput({.forward = 0.8F, .right = turn});
            world.step(kStep);
        }

        return world.computeStateHash();
    }

    jolt::Backend backend;
};

TEST_F(PhysicsDeterminism3DTest, StepsAFixedSceneToTheSameHashOnEveryPlatform) {
    const std::uint64_t hash = run();
    EXPECT_EQ(hash, run());
    EXPECT_EQ(hash, kGoldenHash) << std::hex << hash;
}

} // namespace haylen::physics3d
