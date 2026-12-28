#include <gtest/gtest.h>

#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <vector>

#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/Joint3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/physics/PortableStateError3D.hpp"
#include "support/PortableStates3D.hpp"

namespace haylen::physics3d {

class PhysicsPortableState3DTest : public ::testing::Test {
  protected:
    using Problem = PortableStateError3D::Problem;

    // The places of the header of a state: its version, its gravity, its count of bodies and the type of its first body.
    static constexpr std::size_t kVersionAt = 4;
    static constexpr std::size_t kGravityAt = 8;
    static constexpr std::size_t kBodyCountAt = 44;
    static constexpr std::size_t kFirstBodyAt = 52;

    static std::vector<std::byte> save(test::PortableStates3D& scene) {
        std::vector<std::byte> bytes;
        scene.getWorld().encode(bytes);
        return bytes;
    }

    static void writeUnsigned(std::vector<std::byte>& bytes, std::size_t at, std::uint32_t value) {
        for (std::size_t index = 0; index < 4; ++index) {
            bytes[at + index] = static_cast<std::byte>((value >> (index * 8)) & 0xFFU);
        }
    }
};

TEST_F(PhysicsPortableState3DTest, RestoresEveryBodyAndJointIntoAnotherWorldBuiltInTheSameOrder) {
    test::PortableStates3D first;
    first.run(40);
    std::vector<Body3D> bodies = first.getBodies();
    std::vector<Joint3D> joints = first.getJoints();
    bodies[1].setFriction(0.9F);
    bodies[4].setEnabled(false);
    joints[0].setMotor({.state = Joint3D::MotorState::Position, .targetPosition = 0.4F});
    joints[0].setLimits(-0.6F, 0.6F);
    joints[1].setPlaneHalfConeAngle(0.25F);
    joints[2].setEnabled(false);
    joints[3].setAxis(Joint3D::Axis::X, {.mode = Joint3D::AxisMode::Limited, .lower = -0.2F, .upper = 0.3F, .friction = 2.0F});
    joints[4].setBreakTorque(500.0F);
    first.getWorld().setGravity({0.0F, -3.0F, 0.0F});
    const std::vector<std::byte> bytes = save(first);

    test::PortableStates3D second;
    ASSERT_EQ(second.restore(bytes), std::nullopt);
    for (std::size_t index = 0; index < bodies.size(); ++index) {
        const Body3D& saved = bodies[index];
        const Body3D& restored = second.getBodies()[index];
        EXPECT_LT((restored.getPosition() - saved.getPosition()).getLength(), 1.0e-5F) << index;
        EXPECT_NEAR(std::abs(math::Quat::dot(restored.getRotation(), saved.getRotation())), 1.0F, 1.0e-6F) << index;
        EXPECT_EQ(restored.getType(), saved.getType()) << index;
        EXPECT_EQ(restored.isEnabled(), saved.isEnabled()) << index;
        EXPECT_EQ(restored.isAwake(), saved.isAwake()) << index;
        EXPECT_EQ(restored.getFriction(), saved.getFriction()) << index;
        if (saved.getType() != Body3D::Type::Static) {
            EXPECT_EQ(restored.getLinearVelocity(), saved.getLinearVelocity()) << index;
            EXPECT_EQ(restored.getAngularVelocity(), saved.getAngularVelocity()) << index;
        }
    }

    const std::vector<Joint3D>& restoredJoints = second.getJoints();
    EXPECT_EQ(second.getWorld().getGravity(), math::Vec3(0.0F, -3.0F, 0.0F));
    EXPECT_EQ(restoredJoints[0].getMotor().state, Joint3D::MotorState::Position);
    EXPECT_EQ(restoredJoints[0].getMotor().targetPosition, 0.4F);
    EXPECT_EQ(restoredJoints[0].getUpper(), 0.6F);
    EXPECT_EQ(restoredJoints[0].getBreakForce(), 1.0e6F);
    EXPECT_EQ(restoredJoints[1].getPlaneHalfConeAngle(), 0.25F);
    EXPECT_FALSE(restoredJoints[2].isEnabled());
    EXPECT_EQ(restoredJoints[3].getAxis(Joint3D::Axis::X).upper, 0.3F);
    EXPECT_EQ(restoredJoints[3].getAxis(Joint3D::Axis::X).friction, 2.0F);
    EXPECT_EQ(restoredJoints[4].getBreakTorque(), 500.0F);
    EXPECT_EQ(save(second).size(), bytes.size());
}

TEST_F(PhysicsPortableState3DTest, StepsOnCloseToTheWorldThatSavedIt) {
    test::PortableStates3D first;
    first.run(30);
    test::PortableStates3D second;
    ASSERT_EQ(second.restore(save(first)), std::nullopt);

    first.run(60);
    second.run(60);
    for (std::size_t index = 0; index < first.getBodies().size(); ++index) {
        const math::Vec3 apart = first.getBodies()[index].getPosition() - second.getBodies()[index].getPosition();
        EXPECT_LT(apart.getLength(), 0.05F) << index;
    }
}

TEST_F(PhysicsPortableState3DTest, RefusesAStateOfAWorldThatHoldsOtherBodiesOrJointsAndKeepsTheWorld) {
    test::PortableStates3D first;
    first.run(20);
    const std::vector<std::byte> bytes = save(first);

    test::PortableStates3D grown;
    static_cast<void>(grown.getWorld().addBody({.shape = grown.getBodies()[1].getShape(), .position = {0.0F, 9.0F, 0.0F}}));
    const std::uint64_t before = grown.getWorld().computeStateHash();
    EXPECT_EQ(grown.restore(bytes), Problem::World);
    EXPECT_EQ(grown.getWorld().computeStateHash(), before);

    test::PortableStates3D unjointed;
    Joint3D distance = unjointed.getJoints()[2];
    distance.destroy();
    EXPECT_EQ(unjointed.restore(bytes), Problem::World);

    test::PortableStates3D turned;
    Body3D crate = turned.getBodies()[1];
    crate.setType(Body3D::Type::Kinematic);
    EXPECT_EQ(turned.restore(bytes), std::nullopt);
    EXPECT_EQ(turned.getBodies()[1].getType(), Body3D::Type::Dynamic);
}

TEST_F(PhysicsPortableState3DTest, RefusesDamagedStatesAndKeepsTheWorld) {
    test::PortableStates3D first;
    first.run(20);
    const std::vector<std::byte> bytes = save(first);
    test::PortableStates3D second;
    const std::uint64_t before = second.getWorld().computeStateHash();

    for (std::size_t size = 0; size < bytes.size(); ++size) {
        ASSERT_NE(second.restore(std::span(bytes).first(size)), std::nullopt) << size;
    }

    std::vector<std::byte> misnamed = bytes;
    misnamed[0] = std::byte{'X'};
    EXPECT_EQ(second.restore(misnamed), Problem::Structure);

    std::vector<std::byte> newer = bytes;
    writeUnsigned(newer, kVersionAt, 3);
    EXPECT_EQ(second.restore(newer), Problem::Version);

    std::vector<std::byte> longer = bytes;
    longer.push_back(std::byte{0});
    EXPECT_EQ(second.restore(longer), Problem::Structure);

    std::vector<std::byte> crowded = bytes;
    writeUnsigned(crowded, kBodyCountAt, std::numeric_limits<std::uint32_t>::max());
    EXPECT_EQ(second.restore(crowded), Problem::Structure);

    std::vector<std::byte> unnumbered = bytes;
    writeUnsigned(unnumbered, kGravityAt, std::bit_cast<std::uint32_t>(std::numeric_limits<float>::quiet_NaN()));
    EXPECT_EQ(second.restore(unnumbered), Problem::Value);

    std::vector<std::byte> unbounded = bytes;
    writeUnsigned(unbounded, kGravityAt, std::bit_cast<std::uint32_t>(std::numeric_limits<float>::infinity()));
    EXPECT_EQ(second.restore(unbounded), Problem::Value);

    std::vector<std::byte> untyped = bytes;
    untyped[kFirstBodyAt] = std::byte{9};
    EXPECT_EQ(second.restore(untyped), Problem::Value);

    EXPECT_EQ(second.getWorld().computeStateHash(), before);
}

TEST_F(PhysicsPortableState3DTest, RefusesTheDamageOfTheFuzzerOnlyAsAStateItDoesNotTake) {
    test::PortableStates3D scene;
    const std::vector<std::vector<std::uint8_t>> inputs{
        {0, 30, 0, 0xFF, 0x80, 0x7F}, {0, 40, 0, 0x01}, {0, 0, 1, 0xFF, 0xFF, 0xFF, 0xFF}, {2, 200, 0, 0x7F, 0xC0}, {1, 'H', 'P', 'W', '3', 1, 0, 0, 0}, {0x0A, 0x1E, 0x1E, 0x35}, {0, 251, 190, 63, 35}, {0, 25, 173, 63}, {0x2C, 0x30, 0x45, 0x02, 0x28, 0x00, 0x45, 0x0F},
    };
    for (const std::vector<std::uint8_t>& input : inputs) {
        const std::vector<std::byte> damaged = test::PortableStates3D::damage(input);
        static_cast<void>(scene.restore(damaged));
    }

    EXPECT_EQ(scene.restore(test::PortableStates3D::damage(std::vector<std::uint8_t>{0, 0, 0})), std::nullopt);
}

} // namespace haylen::physics3d
