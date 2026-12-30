#include <gtest/gtest.h>

#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

#include "3d/physics/jolt/Backend3D.hpp"
#include "haylen/3d/animation/ModifierPose3D.hpp"
#include "haylen/3d/animation/Pose3D.hpp"
#include "haylen/3d/animation/Skeleton3D.hpp"
#include "haylen/3d/animation/SkeletonModifier3D.hpp"
#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/3d/physics/Joint3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/physics/Ragdoll3D.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Transform3D.hpp"
#include "support/AllocationTracker.hpp"

namespace haylen::physics3d {

class Ragdoll3DTest : public ::testing::Test {
  protected:
    static constexpr float kStep = 1.0F / 60.0F;

    static void run(PhysicsWorld3D& world, int steps) {
        for (int step = 0; step < steps; ++step) {
            world.step(kStep);
        }
    }

    // A small figure: hips at the root, a spine above them, a head above the spine and an arm out of the side of the spine.
    [[nodiscard]] static std::shared_ptr<const animation3d::Skeleton3D> makeSkeleton() {
        std::vector<animation3d::Skeleton3D::Bone> bones;
        bones.push_back({.name = "root", .parent = std::nullopt, .rest = {.position = {}, .rotation = math::Quat::identity()}});
        bones.push_back({.name = "hips", .parent = 0, .rest = {.position = {0.0F, 1.0F, 0.0F}, .rotation = math::Quat::identity()}});
        bones.push_back({.name = "spine", .parent = 1, .rest = {.position = {0.0F, 0.3F, 0.0F}, .rotation = math::Quat::identity()}});
        bones.push_back({.name = "head", .parent = 2, .rest = {.position = {0.0F, 0.4F, 0.0F}, .rotation = math::Quat::identity()}});
        bones.push_back({.name = "arm", .parent = 2, .rest = {.position = {0.2F, 0.3F, 0.0F}, .rotation = math::Quat::fromAxisAngle({0.0F, 0.0F, 1.0F}, -1.5707964F)}});
        return std::make_shared<const animation3d::Skeleton3D>(std::move(bones));
    }

    [[nodiscard]] Ragdoll3D::Options makeOptions(Body3D::Transform placement) const {
        const std::shared_ptr<const CollisionShape3D> limb = backend->createShape({.geometry = CollisionShape3D::Capsule{.height = 0.3F, .radius = 0.08F}});
        const std::shared_ptr<const CollisionShape3D> block = backend->createShape({.geometry = CollisionShape3D::Box{.size = {0.3F, 0.25F, 0.2F}}});
        return {
            .skeleton = skeleton,
            .parts =
                {
                    {.bone = "hips", .shape = block, .position = {0.0F, 0.1F, 0.0F}},
                    {.bone = "spine", .shape = block, .position = {0.0F, 0.15F, 0.0F}, .swingLimit = 0.8F},
                    {.bone = "head", .shape = backend->createShape({.geometry = CollisionShape3D::Sphere{.radius = 0.12F}}), .position = {0.0F, 0.12F, 0.0F}},
                    {.bone = "arm", .shape = limb, .position = {0.0F, 0.17F, 0.0F}, .swingLimit = 1.2F},
                },
            .placement = placement,
        };
    }

    // Runs the modifier once over the pose for a skeleton placed in the world at the origin, as an animator does in an update of the seconds.
    void modify(animation3d::SkeletonModifier3D& modifier, animation3d::Pose3D& pose, const math::Transform3D& origin, float seconds) {
        animation3d::ModifierPose3D view(pose, room, origin, seconds);
        modifier.apply(view);
        pose.computeModelMatrices();
    }

    void addFloor(PhysicsWorld3D& world) const {
        world.addBody({.type = Body3D::Type::Static, .shape = backend->createShape({.geometry = CollisionShape3D::Box{.size = {40.0F, 1.0F, 40.0F}}}), .position = {0.0F, -0.5F, 0.0F}});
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
    std::shared_ptr<const animation3d::Skeleton3D> skeleton = makeSkeleton();
    std::vector<math::Transform3D> room = std::vector<math::Transform3D>(skeleton->getBoneCount());
};

TEST_F(Ragdoll3DTest, FallsLimpOntoTheFloorWithItsLimbsHeldByTheirJoints) {
    PhysicsWorld3D world({}, backend);
    addFloor(world);
    const Ragdoll3D ragdoll(world, makeOptions({.position = {0.0F, 1.0F, 0.0F}}));
    EXPECT_EQ(ragdoll.getPartCount(), 4U);
    EXPECT_EQ(world.getStats().bodies, 5);
    EXPECT_FALSE(ragdoll.getJoint(0).has_value());
    ASSERT_TRUE(ragdoll.getJoint(3).has_value());
    EXPECT_EQ(ragdoll.getJoint(3)->getType(), Joint3D::Type::SwingTwist);
    EXPECT_EQ(ragdoll.getJoint(3)->getFirst(), ragdoll.getBody(1));
    EXPECT_NEAR(ragdoll.getBody(2).getPosition().y, 1.0F + 1.0F + 0.3F + 0.4F + 0.12F, 1.0e-4F);

    run(world, 240);
    for (std::size_t part = 0; part < ragdoll.getPartCount(); ++part) {
        EXPECT_GT(ragdoll.getBody(part).getPosition().y, -0.05F);
        EXPECT_LT(ragdoll.getBody(part).getPosition().y, 0.8F);
    }

    EXPECT_LT(math::Vec3::distance(ragdoll.getBody(1).getPosition(), ragdoll.getBody(2).getPosition()), 0.45F);
    EXPECT_EQ(ragdoll.findPart("spine"), std::optional<std::size_t>(1));
    EXPECT_FALSE(ragdoll.findPart("root").has_value());
}

TEST_F(Ragdoll3DTest, FollowsAnAnimatedPoseWithItsMotors) {
    PhysicsWorld3D world({.gravity = {}}, backend);
    Ragdoll3D ragdoll(world, makeOptions({}));
    animation3d::Pose3D pose(skeleton);
    pose.getLocalTransforms()[2].rotation = math::Quat::fromAxisAngle({0.0F, 0.0F, 1.0F}, 0.6F);
    ragdoll.driveToPose(pose);
    ragdoll.setMotorStrength(1.0F);
    run(world, 180);

    const math::Quat relative = ragdoll.getBody(0).getRotation().getInverse() * ragdoll.getBody(1).getRotation();
    EXPECT_NEAR(math::Quat::angleBetween(relative, math::Quat::fromAxisAngle({0.0F, 0.0F, 1.0F}, 0.6F)), 0.0F, 0.05F);
    ASSERT_TRUE(ragdoll.getJoint(1).has_value());
    EXPECT_EQ(ragdoll.getJoint(1)->getMotor().state, Joint3D::MotorState::Position);

    ragdoll.setMotorStrength(0.0F);
    EXPECT_EQ(ragdoll.getJoint(1)->getMotor(Joint3D::MotorSlot::Swing).state, Joint3D::MotorState::Off);
    EXPECT_EQ(refusal<std::invalid_argument>([&] { ragdoll.setMotorStrength(1.5F); }), "The motor strength of a 3D ragdoll goes from 0, limp, to 1, which drives at its max motor torque.");
}

TEST_F(Ragdoll3DTest, LeavesAnAnimationWithTheVelocityItHad) {
    PhysicsWorld3D world({.gravity = {}}, backend);
    Ragdoll3D ragdoll(world, makeOptions({}));
    const animation3d::Pose3D pose(skeleton);
    EXPECT_EQ(refusal<std::logic_error>([&] { ragdoll.moveToPose(pose, {}, kStep); }), "Only a kinematic 3D ragdoll moves along a pose. Make it kinematic first, or drive a dynamic one with its motors.");

    ragdoll.setKinematic(true);
    EXPECT_TRUE(ragdoll.isKinematic());
    for (int step = 1; step <= 30; ++step) {
        ragdoll.moveToPose(pose, {.position = {static_cast<float>(step) * kStep * 2.0F, 0.0F, 0.0F}}, kStep);
        world.step(kStep);
    }

    EXPECT_NEAR(ragdoll.getBody(0).getPosition().x, 1.0F, 1.0e-3F);
    ragdoll.setKinematic(false);
    world.step(kStep);
    EXPECT_NEAR(ragdoll.getBody(0).getLinearVelocity().x, 2.0F, 0.05F);
    EXPECT_EQ(ragdoll.getBody(3).getType(), Body3D::Type::Dynamic);
}

TEST_F(Ragdoll3DTest, ReadsItsPoseBackSoAnAnimationBlendsFromIt) {
    PhysicsWorld3D world({.gravity = {}}, backend);
    Ragdoll3D ragdoll(world, makeOptions({}));
    animation3d::Pose3D bent(skeleton);
    const math::Quat bend = math::Quat::fromAxisAngle({1.0F, 0.0F, 0.0F}, 0.4F);
    bent.getLocalTransforms()[3].rotation = bend;
    const Body3D::Transform placement{.position = {3.0F, 0.5F, -2.0F}, .rotation = math::Quat::fromAxisAngle({0.0F, 1.0F, 0.0F}, 1.0F)};
    ragdoll.setPose(bent, placement);

    animation3d::Pose3D read(skeleton);
    const test::AllocationTracker tracker;
    const Body3D::Transform found = ragdoll.readPose(read);
    EXPECT_EQ(tracker.getTotal(), 0U);
    EXPECT_NEAR(math::Vec3::distance(found.position, placement.position), 0.0F, 1.0e-4F);
    EXPECT_NEAR(math::Quat::angleBetween(found.rotation, placement.rotation), 0.0F, 1.0e-3F);
    EXPECT_NEAR(math::Quat::angleBetween(read.getLocalTransforms()[3].rotation, bend), 0.0F, 1.0e-3F);
    EXPECT_NEAR(math::Vec3::distance(read.getLocalTransforms()[3].position, {0.0F, 0.4F, 0.0F}), 0.0F, 1.0e-4F);

    const animation3d::Pose3D other(std::make_shared<const animation3d::Skeleton3D>(std::vector<animation3d::Skeleton3D::Bone>{{.name = "solo"}}));
    EXPECT_EQ(refusal<std::invalid_argument>([&] { ragdoll.setPose(other, {}); }), "A 3D ragdoll takes the poses of its own skeleton.");
}

// A skeleton that a tool exported in centimeters scales its root, and an animation squashes a figure that lands and scales one that vanishes to nothing.
TEST_F(Ragdoll3DTest, ReadsItsPoseBackUnderBonesOfAnyScale) {
    PhysicsWorld3D world({.gravity = {}}, backend);
    Ragdoll3D ragdoll(world, makeOptions({}));
    const Body3D::Transform placement{.position = {3.0F, 0.5F, -2.0F}, .rotation = math::Quat::fromAxisAngle({0.0F, 1.0F, 0.0F}, 1.0F)};
    for (const math::Vec3 scale : {math::Vec3{0.01F, 0.01F, 0.01F}, math::Vec3{1.2F, 0.7F, 1.2F}, math::Vec3{-1.0F, 1.0F, 1.0F}, math::Vec3{}}) {
        animation3d::Pose3D posed(skeleton);
        const std::span<math::Transform3D> bones = posed.getLocalTransforms();
        bones[0].rotation = math::Quat::fromAxisAngle({0.0F, 0.0F, 1.0F}, 0.3F);
        bones[0].scale = scale;
        bones[1].scale = {1.1F, 0.9F, 1.1F};
        bones[3].rotation = math::Quat::fromAxisAngle({1.0F, 0.0F, 0.0F}, 0.4F);
        ragdoll.setPose(posed, placement);

        animation3d::Pose3D read = posed;
        const Body3D::Transform found = ragdoll.readPose(read);
        EXPECT_NEAR(math::Vec3::distance(found.position, placement.position), 0.0F, 1.0e-4F);
        EXPECT_NEAR(math::Quat::angleBetween(found.rotation, placement.rotation), 0.0F, 1.0e-3F);
        for (std::size_t bone = 0; bone < bones.size(); ++bone) {
            EXPECT_TRUE(math::Transform3D::approximately(read.getLocalTransforms()[bone], bones[bone], 1.0e-3F)) << "bone " << bone << " under a root scaled by " << scale.x;
        }
    }
}

TEST_F(Ragdoll3DTest, RefusesPartsThatFormNoTree) {
    PhysicsWorld3D world({}, backend);
    Ragdoll3D::Options missing = makeOptions({});
    missing.parts[2].bone = "tail";
    EXPECT_EQ(refusal<std::invalid_argument>([&] { const Ragdoll3D made(world, missing); }), "A part of a 3D ragdoll names the bone \"tail\", which its skeleton lacks.");

    Ragdoll3D::Options twice = makeOptions({});
    twice.parts[3].bone = "head";
    EXPECT_EQ(refusal<std::invalid_argument>([&] { const Ragdoll3D made(world, twice); }), "Two parts of a 3D ragdoll name the bone \"head\". Give each bone one part at most.");

    Ragdoll3D::Options forest = makeOptions({});
    forest.parts.erase(forest.parts.begin(), forest.parts.begin() + 2);
    EXPECT_EQ(refusal<std::invalid_argument>([&] { const Ragdoll3D made(world, forest); }), "The parts of a 3D ragdoll form one tree, so exactly one of them has no ancestor bone with a part.");
    EXPECT_EQ(world.getStats().bodies, 0);
}

// An arm that comes off with its joint flies on its own, and a head whose body left keeps its bone where the animation has it, while the rest of the ragdoll goes on.
TEST_F(Ragdoll3DTest, GoesOnWithoutTheLimbsThatCameOff) {
    PhysicsWorld3D world({.gravity = {}}, backend);
    Ragdoll3D ragdoll(world, makeOptions({}));
    ragdoll.getModifier()->bind(*skeleton);
    std::optional<Joint3D> shoulder = ragdoll.getJoint(3);
    ASSERT_TRUE(shoulder);
    shoulder->remove();
    Body3D head = ragdoll.getBody(2);
    head.remove();
    Body3D arm = ragdoll.getBody(3);
    arm.setLinearVelocity({3.0F, 0.0F, 0.0F});

    animation3d::Pose3D pose(skeleton);
    ragdoll.setMotorStrength(1.0F);
    ragdoll.driveToPose(pose);
    run(world, 60);
    EXPECT_GT(arm.getPosition().x, 2.0F);
    modify(*ragdoll.getModifier(), pose, {}, kStep);
    EXPECT_TRUE(ragdoll.getModifier()->isMoving());
    EXPECT_EQ(pose.getLocalTransforms()[3].position, skeleton->getBones()[3].rest.position);

    ragdoll.setKinematic(true);
    ragdoll.setPose(pose, {});
    ragdoll.moveToPose(pose, {}, kStep);
    static_cast<void>(ragdoll.readPose(pose));
    EXPECT_TRUE(ragdoll.isValid());
}

TEST_F(Ragdoll3DTest, TakesItsBodiesOutOfTheWorldWhenDestroyed) {
    PhysicsWorld3D world({}, backend);
    Ragdoll3D ragdoll(world, makeOptions({}));
    const Body3D hips = ragdoll.getBody(0);
    ragdoll.remove();
    EXPECT_FALSE(ragdoll.isValid());
    EXPECT_FALSE(hips.isValid());
    EXPECT_EQ(world.getStats().bodies, 0);
    EXPECT_EQ(refusal<std::logic_error>([&] { ragdoll.setKinematic(true); }), "The 3D ragdoll was removed.");

    Ragdoll3D outlived(world, makeOptions({}));
    world.destroy();
    EXPECT_FALSE(outlived.isValid());
    outlived.remove();
}

TEST_F(Ragdoll3DTest, DrivesStepsAndReadsWithoutAllocating) {
    PhysicsWorld3D world({}, backend);
    addFloor(world);
    Ragdoll3D ragdoll(world, makeOptions({.position = {0.0F, 0.5F, 0.0F}}));
    animation3d::Pose3D pose(skeleton);
    ragdoll.setMotorStrength(0.5F);
    run(world, 120);

    const test::AllocationTracker tracker;
    for (int step = 0; step < 30; ++step) {
        pose.getLocalTransforms()[4].rotation = math::Quat::fromAxisAngle({0.0F, 0.0F, 1.0F}, -1.5F + 0.01F * static_cast<float>(step));
        ragdoll.driveToPose(pose);
        world.step(kStep);
        static_cast<void>(ragdoll.readPose(pose));
    }

    EXPECT_EQ(tracker.getTotal(), 0U);
}

TEST_F(Ragdoll3DTest, FollowsAnAnimatorAsKinematicBodiesAndShowsItsFallThroughItsModifier) {
    PhysicsWorld3D world({}, backend);
    addFloor(world);
    Ragdoll3D ragdoll(world, makeOptions({}));
    const std::shared_ptr<animation3d::SkeletonModifier3D> modifier = ragdoll.getModifier();
    ASSERT_NE(modifier, nullptr);
    modifier->bind(*skeleton);
    ragdoll.setKinematic(true);

    // The first update places the parts at the animated pose, and a kinematic ragdoll leaves the pose to the animation.
    animation3d::Pose3D pose(skeleton);
    const math::Quat lean = math::Quat::fromAxisAngle({0.0F, 0.0F, 1.0F}, 0.3F);
    pose.getLocalTransforms()[2].rotation = lean;
    modify(*modifier, pose, {.position = {2.0F, 0.0F, 0.0F}}, kStep);
    EXPECT_NEAR(math::Vec3::distance(ragdoll.getBody(0).getPosition(), {2.0F, 1.1F, 0.0F}), 0.0F, 1.0e-4F);
    EXPECT_NEAR(math::Quat::angleBetween(pose.getLocalTransforms()[2].rotation, lean), 0.0F, 1.0e-5F);

    for (int step = 1; step <= 30; ++step) {
        modify(*modifier, pose, {.position = {2.0F + static_cast<float>(step) * kStep, 0.0F, 0.0F}}, kStep);
        world.step(kStep);
    }
    EXPECT_NEAR(ragdoll.getBody(0).getPosition().x, 2.5F, 1.0e-3F);

    // Once dynamic, the ragdoll falls with the speed of the animation, and the modifier writes the bones as its bodies stand in the space of the skeleton.
    ragdoll.setKinematic(false);
    run(world, 240);
    animation3d::Pose3D fallen(skeleton);
    const math::Transform3D origin{.position = {2.5F, 0.0F, 0.0F}};
    modify(*modifier, fallen, origin, kStep);
    const math::Transform3D hips{.position = ragdoll.getBody(0).getPosition(), .rotation = ragdoll.getBody(0).getRotation()};
    const math::Transform3D expected = origin.getInverse() * hips * math::Transform3D{.position = {0.0F, 0.1F, 0.0F}}.getInverse();
    EXPECT_NEAR(math::Vec3::distance(fallen.getModelMatrices()[1].getTranslation(), expected.position), 0.0F, 1.0e-4F);
    EXPECT_LT(fallen.getModelMatrices()[1].getTranslation().y, 0.8F);
    EXPECT_EQ(fallen.getLocalTransforms()[0].position, skeleton->getBones()[0].rest.position);

    // A removed ragdoll leaves the pose to the animation, and the modifier takes no other skeleton.
    ragdoll.remove();
    animation3d::Pose3D after(skeleton);
    modify(*modifier, after, origin, kStep);
    EXPECT_EQ(after.getLocalTransforms()[1].position, skeleton->getBones()[1].rest.position);

    Ragdoll3D other(world, makeOptions({}));
    const animation3d::Skeleton3D copy = *skeleton;
    EXPECT_EQ(refusal<std::invalid_argument>([&] { other.getModifier()->bind(copy); }), "The modifier of a 3D ragdoll joins only an animator of the skeleton of the ragdoll. Give the animator the skeleton of the ragdoll.");
}

// A display of 240 hertz updates the animator four times between two steps, and the ragdoll still walks with the animation instead of leaping ahead and back, and rests once the animation stops.
TEST_F(Ragdoll3DTest, FollowsAnAnimatorOnAFastDisplay) {
    PhysicsWorld3D world({.gravity = {}}, backend);
    Ragdoll3D ragdoll(world, makeOptions({}));
    const std::shared_ptr<animation3d::SkeletonModifier3D> modifier = ragdoll.getModifier();
    modifier->bind(*skeleton);
    ragdoll.setKinematic(true);
    animation3d::Pose3D pose(skeleton);
    modify(*modifier, pose, {}, kStep / 4.0F);
    for (int frame = 1; frame <= 120; ++frame) {
        const float x = static_cast<float>(frame) * kStep / 4.0F;
        modify(*modifier, pose, {.position = {x, 0.0F, 0.0F}}, kStep / 4.0F);
        if (frame % 4 == 0) {
            world.step(kStep);
            ASSERT_NEAR(ragdoll.getBody(0).getPosition().x, x, 1.0e-3F);
        }
    }

    EXPECT_NEAR(ragdoll.getBody(0).getLinearVelocity().x, 1.0F, 0.01F);
    run(world, 30);
    EXPECT_NEAR(ragdoll.getBody(0).getPosition().x, 0.5F, 1.0e-3F);
}

TEST_F(Ragdoll3DTest, DrivesItsMotorsToThePoseBeforeItsModifier) {
    PhysicsWorld3D world({.gravity = {}}, backend);
    Ragdoll3D ragdoll(world, makeOptions({}));
    const std::shared_ptr<animation3d::SkeletonModifier3D> modifier = ragdoll.getModifier();
    modifier->bind(*skeleton);
    ragdoll.setMotorStrength(1.0F);
    const math::Quat bend = math::Quat::fromAxisAngle({0.0F, 0.0F, 1.0F}, 0.6F);
    animation3d::Pose3D animated(skeleton);
    modify(*modifier, animated, {}, kStep);
    for (int step = 0; step < 180; ++step) {
        animated.setRest();
        animated.getLocalTransforms()[2].rotation = bend;
        modify(*modifier, animated, {}, kStep);
        world.step(kStep);
    }

    const math::Quat relative = ragdoll.getBody(0).getRotation().getInverse() * ragdoll.getBody(1).getRotation();
    EXPECT_NEAR(math::Quat::angleBetween(relative, bend), 0.0F, 0.05F);
}

} // namespace haylen::physics3d
