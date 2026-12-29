#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "haylen/3d/animation/CcdIk3D.hpp"
#include "haylen/3d/animation/ChainLimits3D.hpp"
#include "haylen/3d/animation/ConvertTransform3D.hpp"
#include "haylen/3d/animation/CopyTransform3D.hpp"
#include "haylen/3d/animation/FabrikIk3D.hpp"
#include "haylen/3d/animation/FootPlacement3D.hpp"
#include "haylen/3d/animation/Ground3D.hpp"
#include "haylen/3d/animation/JacobianIk3D.hpp"
#include "haylen/3d/animation/JointLimit3D.hpp"
#include "haylen/3d/animation/LimitAngularVelocity3D.hpp"
#include "haylen/3d/animation/LimitRotation3D.hpp"
#include "haylen/3d/animation/LookAt3D.hpp"
#include "haylen/3d/animation/ModifierPose3D.hpp"
#include "haylen/3d/animation/Pose3D.hpp"
#include "haylen/3d/animation/Skeleton3D.hpp"
#include "haylen/3d/animation/SkeletonModifier3D.hpp"
#include "haylen/3d/animation/SkeletonModifiers3D.hpp"
#include "haylen/3d/animation/SplineIk3D.hpp"
#include "haylen/3d/animation/SpringBones3D.hpp"
#include "haylen/3d/animation/TrackedBody3D.hpp"
#include "haylen/3d/animation/TrackedFace3D.hpp"
#include "haylen/3d/animation/TrackedHand3D.hpp"
#include "haylen/3d/animation/TwistDistribution3D.hpp"
#include "haylen/3d/animation/TwoBoneIk3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Transform3D.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/xr/Body.hpp"
#include "haylen/xr/Face.hpp"
#include "haylen/xr/Hand.hpp"
#include "haylen/xr/SessionClient.hpp"

namespace haylen::animation3d {

class SkeletonModifier3DTest : public ::testing::Test {
  protected:
    // A pose of a skeleton with the room of its model transforms, which a modifier moves as an animator does, with the skeleton at the origin of the world.
    struct Posed {
        explicit Posed(std::shared_ptr<const Skeleton3D> skeleton) : pose(std::move(skeleton)), room(pose.getSkeleton().getBoneCount()) {}

        [[nodiscard]] ModifierPose3D view() {
            return ModifierPose3D(pose, room, math::Transform3D{}, 1.0F / 60.0F);
        }

        // Binds the modifier, aims it at the position and lets it move the pose once.
        void run(SkeletonModifier3D& modifier, math::Vec3 target) {
            modifier.bind(pose.getSkeleton());
            modifier.setTarget({.transform = {.position = target}});
            ModifierPose3D moved = view();
            modifier.apply(moved);
        }

        [[nodiscard]] math::Vec3 positionOf(std::size_t bone) {
            return view().getModelTransform(bone).position;
        }

        [[nodiscard]] math::Vec3 forwardOf(std::size_t bone) {
            return view().getModelTransform(bone).rotation.rotate({0.0F, 0.0F, 1.0F});
        }

        Pose3D pose;
        std::vector<math::Transform3D> room;
    };

    // A leg that hangs from the hip a meter above the ground, half a meter for the thigh and half for the shin.
    static std::shared_ptr<const Skeleton3D> leg() {
        return std::make_shared<const Skeleton3D>(std::vector<Skeleton3D::Bone>{
            {.name = "Hip", .rest = {.position = {0.0F, 1.0F, 0.0F}}},
            {.name = "Knee", .parent = 0, .rest = {.position = {0.0F, -0.5F, 0.0F}}},
            {.name = "Foot", .parent = 1, .rest = {.position = {0.0F, -0.5F, 0.0F}}},
        });
    }

    // An arm of three bones of one meter along x, with the tip of the hand at its end.
    static std::shared_ptr<const Skeleton3D> arm() {
        return std::make_shared<const Skeleton3D>(std::vector<Skeleton3D::Bone>{
            {.name = "Shoulder"},
            {.name = "Elbow", .parent = 0, .rest = {.position = {1.0F, 0.0F, 0.0F}}},
            {.name = "Wrist", .parent = 1, .rest = {.position = {1.0F, 0.0F, 0.0F}}},
            {.name = "Tip", .parent = 2, .rest = {.position = {1.0F, 0.0F, 0.0F}}},
        });
    }

    // A neck with a head above it, which faces along z at rest, and a prop held a meter in front of the neck.
    static std::shared_ptr<const Skeleton3D> neck() {
        return std::make_shared<const Skeleton3D>(std::vector<Skeleton3D::Bone>{
            {.name = "Neck", .rest = {.position = {0.0F, 1.5F, 0.0F}}},
            {.name = "Head", .parent = 0, .rest = {.position = {0.0F, 0.2F, 0.0F}}},
            {.name = "Prop", .parent = 0, .rest = {.position = {0.0F, 0.0F, 1.0F}}},
        });
    }

    // Runs updates of the seconds, a sixtieth of a second by default, each from the rest pose as the clips of an animator write it, with the skeleton at the place in the world, and returns where the tip of the arm lies in the world.
    static math::Vec3 swing(Posed& posed, SkeletonModifier3D& modifier, const math::Transform3D& world, std::size_t updates, float seconds = 1.0F / 60.0F) {
        math::Vec3 tip;
        for (std::size_t update = 0; update < updates; ++update) {
            posed.pose.setRest();
            ModifierPose3D moved(posed.pose, posed.room, world, seconds);
            modifier.apply(moved);
            tip = world.apply(moved.getModelTransform(3).position);
        }
        return tip;
    }

    // A flat ground through a point with a normal, which every tree stands on.
    struct Plane final : Ground3D {
        math::Vec3 point{};
        math::Vec3 normal = math::Vec3::up();

        [[nodiscard]] std::optional<Hit> cast(const nodes3d::NodeTree3D&, const math::Ray3D& ray, std::span<const std::string>) const override {
            const float facing = math::Vec3::dot(ray.direction, normal);
            if (facing >= 0.0F) {
                return std::nullopt;
            }

            const float distance = math::Vec3::dot(point - ray.origin, normal) / facing;
            if (distance < 0.0F || distance > ray.length) {
                return std::nullopt;
            }

            return Hit{.point = ray.origin + ray.direction * distance, .normal = normal};
        }
    };

    // Runs updates of a sixtieth of a second on the ground, each from the rest pose, and returns where the bone lies in the space of the skeleton.
    static math::Vec3 stand(Posed& posed, SkeletonModifier3D& modifier, const Ground3D& ground, std::size_t bone, std::size_t updates) {
        const std::shared_ptr<nodes3d::NodeTree3D> tree = nodes3d::NodeTree3D::create();
        for (std::size_t update = 0; update < updates; ++update) {
            posed.pose.setRest();
            ModifierPose3D moved(posed.pose, posed.room, math::Transform3D{}, 1.0F / 60.0F, {.ground = &ground, .tree = tree.get()});
            modifier.apply(moved);
        }
        return posed.positionOf(bone);
    }

    // A hand that lies flat along x with its back up, with the wrist at the origin and an index finger of three bones.
    static std::shared_ptr<const Skeleton3D> hand() {
        return std::make_shared<const Skeleton3D>(std::vector<Skeleton3D::Bone>{
            {.name = "Wrist"},
            {.name = "IndexProximal", .parent = 0, .rest = {.position = {0.1F, 0.0F, 0.0F}}},
            {.name = "IndexIntermediate", .parent = 1, .rest = {.position = {0.04F, 0.0F, 0.0F}}},
            {.name = "IndexEnd", .parent = 2, .rest = {.position = {0.03F, 0.0F, 0.0F}}},
        });
    }

    static void place(xr::Hand& tracked, xr::Hand::Joint joint, math::Vec3 position, math::Quat orientation = {}) {
        tracked.joints[static_cast<std::size_t>(joint)].location = {.tracked = true, .pose = {.position = position, .orientation = orientation}};
    }

    // The left arm of an avatar that looks along z with the arm halfway down at rest, and a head over its hips.
    static std::shared_ptr<const Skeleton3D> avatar() {
        return std::make_shared<const Skeleton3D>(std::vector<Skeleton3D::Bone>{
            {.name = "Hips", .rest = {.position = {0.0F, 1.0F, 0.0F}}},
            {.name = "Head", .parent = 0, .rest = {.position = {0.0F, 0.6F, 0.0F}}},
            {.name = "Arm", .parent = 0, .rest = {.position = {0.2F, 0.5F, 0.0F}}},
            {.name = "ForeArm", .parent = 2, .rest = {.position = {0.2F, -0.2F, 0.0F}}},
            {.name = "Hand", .parent = 3, .rest = {.position = {0.2F, -0.2F, 0.0F}}},
        });
    }

    static void place(xr::Body& person, xr::Body::Joint joint, math::Vec3 position, math::Quat turn = {}, float confidence = 1.0F) {
        person.joints[static_cast<std::size_t>(joint)] = {.location = {.tracked = true, .pose = {.position = position, .orientation = turn}}, .confidence = confidence};
    }

    static void expectNear(math::Vec3 actual, math::Vec3 expected, float tolerance) {
        EXPECT_NEAR(actual.x, expected.x, tolerance);
        EXPECT_NEAR(actual.y, expected.y, tolerance);
        EXPECT_NEAR(actual.z, expected.z, tolerance);
    }
};

TEST_F(SkeletonModifier3DTest, BendsTwoBonesToReachATargetWithTheKneeTowardThePole) {
    Posed posed(leg());
    TwoBoneIk3D ik({.upper = "Hip", .middle = "Knee", .end = "Foot", .pole = {0.0F, 0.0F, 1.0F}});
    posed.run(ik, {0.0F, 0.3F, 0.0F});

    // The foot lands on the target, and the knee bends forward by the height of the triangle of the two bones over the line.
    expectNear(posed.positionOf(2), {0.0F, 0.3F, 0.0F}, 1e-3F);
    expectNear(posed.positionOf(1), {0.0F, 0.65F, 0.357071F}, 1e-3F);

    // A target out of reach straightens the leg toward it.
    posed.run(ik, {0.0F, -1.0F, 0.0F});
    expectNear(posed.positionOf(2), {0.0F, 0.0F, 0.0F}, 1e-3F);
    expectNear(posed.positionOf(1), {0.0F, 0.5F, 0.0F}, 0.01F);

    // An arm that bends to the side opposite to the pole turns half a turn around its line, which leaves the hand on the target.
    Posed bent(arm());
    TwoBoneIk3D back({.upper = "Shoulder", .middle = "Elbow", .end = "Wrist", .pole = {0.0F, 0.0F, 1.0F}});
    bent.run(back, {1.5F, 0.0F, 0.0F});
    TwoBoneIk3D front({.upper = "Shoulder", .middle = "Elbow", .end = "Wrist", .pole = {0.0F, 0.0F, -1.0F}});
    bent.run(front, {1.5F, 0.0F, 0.0F});
    expectNear(bent.positionOf(2), {1.5F, 0.0F, 0.0F}, 1e-3F);
    EXPECT_LT(bent.positionOf(1).z, -0.5F);
}

TEST_F(SkeletonModifier3DTest, ReachesWithCyclicCoordinateDescentWithinTheLimitsOfItsJoints) {
    Posed posed(arm());
    CcdIk3D ik({.chain = BoneChain3D("Shoulder", "Tip"), .iterations = 50});
    posed.run(ik, {1.0F, 1.5F, 0.0F});
    expectNear(posed.positionOf(3), {1.0F, 1.5F, 0.0F}, 0.01F);

    // A cone keeps the elbow, which bends further without it, within its swing from the rest pose, and the arm still reaches.
    EXPECT_GT(posed.pose.getLocalTransforms()[1].rotation.getAngle(), 0.35F);
    Posed limited(arm());
    CcdIk3D stiff({.chain = BoneChain3D("Shoulder", "Tip"), .iterations = 50, .limits = ChainLimits3D({{"Elbow", JointLimit3D{.cone = 0.3F}}})});
    limited.run(stiff, {1.0F, 1.5F, 0.0F});
    EXPECT_LE(limited.pose.getLocalTransforms()[1].rotation.getAngle(), 0.3F + 1e-3F);
    expectNear(limited.positionOf(3), {1.0F, 1.5F, 0.0F}, 0.01F);
}

TEST_F(SkeletonModifier3DTest, ReachesWithForwardAndBackwardPassesAndKeepsTheLengthsOfItsBones) {
    Posed posed(arm());
    FabrikIk3D ik({.chain = BoneChain3D("Shoulder", "Tip"), .iterations = 50});
    posed.run(ik, {1.0F, 1.5F, 0.0F});
    expectNear(posed.positionOf(3), {1.0F, 1.5F, 0.0F}, 0.01F);
    for (std::size_t bone = 1; bone < 4; ++bone) {
        EXPECT_NEAR((posed.positionOf(bone) - posed.positionOf(bone - 1)).getLength(), 1.0F, 1e-3F);
    }

    // The passes of every solver of a chain have a bound, so no description holds a frame up.
    const std::size_t endless = BoneChain3D::kMaxIterations + 1;
    EXPECT_THROW(CcdIk3D({.chain = BoneChain3D("Shoulder", "Tip"), .iterations = endless}), std::invalid_argument);
    EXPECT_THROW(FabrikIk3D({.chain = BoneChain3D("Shoulder", "Tip"), .iterations = endless}), std::invalid_argument);
    EXPECT_THROW(JacobianIk3D({.chain = BoneChain3D("Shoulder", "Tip"), .iterations = endless}), std::invalid_argument);

    // A chain names bones that hang one under the other.
    Posed crossed(arm());
    FabrikIk3D backward({.chain = BoneChain3D("Tip", "Shoulder")});
    EXPECT_THROW(backward.bind(crossed.pose.getSkeleton()), std::invalid_argument);
}

TEST_F(SkeletonModifier3DTest, ReachesWithDampedLeastSquaresByTurningEveryJointAtOnce) {
    Posed posed(arm());
    JacobianIk3D ik({.chain = BoneChain3D("Shoulder", "Tip"), .iterations = 200});
    posed.run(ik, {1.0F, 1.5F, 0.0F});
    expectNear(posed.positionOf(3), {1.0F, 1.5F, 0.0F}, 0.01F);
    for (std::size_t bone = 1; bone < 4; ++bone) {
        EXPECT_NEAR((posed.positionOf(bone) - posed.positionOf(bone - 1)).getLength(), 1.0F, 1e-3F);
    }

    // A cone keeps the elbow, which bends further without it, within its swing from the rest pose, and the arm still reaches.
    EXPECT_GT(posed.pose.getLocalTransforms()[1].rotation.getAngle(), 0.35F);
    Posed limited(arm());
    JacobianIk3D stiff({.chain = BoneChain3D("Shoulder", "Tip"), .iterations = 200, .limits = ChainLimits3D({{"Elbow", JointLimit3D{.cone = 0.3F}}})});
    limited.run(stiff, {1.0F, 1.5F, 0.0F});
    EXPECT_LE(limited.pose.getLocalTransforms()[1].rotation.getAngle(), 0.3F + 1e-3F);
    expectNear(limited.positionOf(3), {1.0F, 1.5F, 0.0F}, 0.01F);

    EXPECT_THROW(JacobianIk3D({.chain = BoneChain3D("Shoulder", "Tip"), .damping = 0.001F}), std::invalid_argument);
}

// No pass bends a chain that lies straight for a target on its line, so the pole picks the side, and a pole on the other side turns the bent chain over without moving its tip.
TEST_F(SkeletonModifier3DTest, BendsAStraightChainTowardThePoleToReachATargetOnItsLine) {
    // clang-format off
    const std::array<std::pair<const char*, std::function<std::shared_ptr<SkeletonModifier3D>(math::Vec3)>>, 3> solvers{{
        {"ccd", [](math::Vec3 pole) { return std::make_shared<CcdIk3D>(CcdIk3D::Settings{.chain = BoneChain3D("Shoulder", "Tip"), .pole = pole}); }},
        {"fabrik", [](math::Vec3 pole) { return std::make_shared<FabrikIk3D>(FabrikIk3D::Settings{.chain = BoneChain3D("Shoulder", "Tip"), .pole = pole}); }},
        {"jacobian", [](math::Vec3 pole) { return std::make_shared<JacobianIk3D>(JacobianIk3D::Settings{.chain = BoneChain3D("Shoulder", "Tip"), .pole = pole}); }},
    }};
    // clang-format on
    for (const auto& [name, make] : solvers) {
        SCOPED_TRACE(name);
        Posed posed(arm());
        for (const float side : {1.0F, -1.0F}) {
            posed.run(*make({0.0F, side, 0.0F}), {1.5F, 0.0F, 0.0F});
            expectNear(posed.positionOf(3), {1.5F, 0.0F, 0.0F}, 2e-3F);
            EXPECT_GT(posed.positionOf(1).y * side, 0.5F);
            EXPECT_GT(posed.positionOf(2).y * side, 0.5F);
        }

        // A target on the root of the chain gives no line to bend beside, so the chain reaches for it from the bend it has.
        posed.run(*make({0.0F, 1.0F, 0.0F}), {});
        EXPECT_LT(posed.positionOf(3).getLength(), 0.5F);
    }
}

TEST_F(SkeletonModifier3DTest, LaysAChainAlongACurveFromItsRootToTheTarget) {
    // A target straight ahead at the length of the chain keeps the arm straight, and a nearer one lets the arm go on past it.
    Posed posed(arm());
    SplineIk3D ik({.chain = BoneChain3D("Shoulder", "Tip")});
    posed.run(ik, {3.0F, 0.0F, 0.0F});
    expectNear(posed.positionOf(2), {2.0F, 0.0F, 0.0F}, 1e-3F);
    expectNear(posed.positionOf(3), {3.0F, 0.0F, 0.0F}, 1e-3F);
    posed.run(ik, {2.0F, 0.0F, 0.0F});
    expectNear(posed.positionOf(3), {3.0F, 0.0F, 0.0F}, 1e-3F);

    // A target turned a quarter around z makes the arm arrive upward, so it curls up along the curve, keeps the lengths of its bones and goes on past the target along the end of the curve.
    Posed curled(arm());
    ik.bind(curled.pose.getSkeleton());
    ik.setTarget({.transform = {.position = {1.5F, 1.5F, 0.0F}, .rotation = math::Quat::fromAxisAngle({0.0F, 0.0F, 1.0F}, math::Math::kPi / 2.0F)}});
    ModifierPose3D moved = curled.view();
    ik.apply(moved);
    for (std::size_t bone = 1; bone < 4; ++bone) {
        EXPECT_NEAR((curled.positionOf(bone) - curled.positionOf(bone - 1)).getLength(), 1.0F, 1e-3F);
    }

    EXPECT_GT(curled.positionOf(1).y, 0.05F);
    EXPECT_NEAR(curled.positionOf(3).x, 1.5F, 0.02F);
    EXPECT_GT(curled.positionOf(3).y, 1.5F);
}

TEST_F(SkeletonModifier3DTest, SwingsSpringBonesUnderGravityAndKeepsThemOutOfTheColliders) {
    Posed posed(arm());
    SpringBones3D hair({.chains = {BoneChain3D("Shoulder", "Tip")}, .stiffness = 0.0F, .damping = 2.0F, .gravity = {0.0F, -9.81F, 0.0F}});
    hair.bind(posed.pose.getSkeleton());
    EXPECT_FALSE(hair.isMoving());

    // The arm starts as the clips hold it, falls, swings and comes to hang straight down with every bone at its length.
    EXPECT_LT(swing(posed, hair, {}, 10).y, 0.0F);
    EXPECT_TRUE(hair.isMoving());
    expectNear(swing(posed, hair, {}, 1200), {0.0F, -3.0F, 0.0F}, 0.01F);
    EXPECT_FALSE(hair.isMoving());

    // A sphere on the shoulder where the wrist would hang keeps every joint out of it by the radius of the joints.
    Posed blocked(arm());
    SpringBones3D held({.chains = {BoneChain3D("Shoulder", "Tip")}, .stiffness = 0.0F, .damping = 2.0F, .gravity = {0.0F, -9.81F, 0.0F}, .colliders = {{.bone = "Shoulder", .radius = 0.3F, .offset = {0.0F, -2.0F, 0.0F}}}});
    held.bind(blocked.pose.getSkeleton());
    static_cast<void>(swing(blocked, held, {}, 1200));
    for (std::size_t bone = 1; bone < 4; ++bone) {
        EXPECT_GE((blocked.positionOf(bone) - math::Vec3{0.0F, -2.0F, 0.0F}).getLength(), 0.32F - 1e-3F);
    }

    // The arm hangs down beside the sphere.
    EXPECT_LT(blocked.positionOf(2).y, -1.5F);
}

TEST_F(SkeletonModifier3DTest, LetsSpringBonesLagBehindAMoveAndReturnToThePoseOfTheClips) {
    Posed posed(arm());
    SpringBones3D tail({.chains = {BoneChain3D("Shoulder", "Tip")}});
    tail.bind(posed.pose.getSkeleton());
    expectNear(swing(posed, tail, {}, 1), {3.0F, 0.0F, 0.0F}, 1e-4F);

    // The character steps up a meter, so the tip trails below the arm and then sways back to where the clips hold it.
    const math::Transform3D raised{.position = {0.0F, 1.0F, 0.0F}};
    EXPECT_LT(swing(posed, tail, raised, 1).y, 0.99F);
    expectNear(swing(posed, tail, raised, 600), {3.0F, 1.0F, 0.0F}, 0.01F);

    // The snapshots take the swing back to a step, and a reset forgets it.
    static_cast<void>(swing(posed, tail, {}, 3));
    std::vector<float> saved;
    tail.save(saved);
    const math::Vec3 next = swing(posed, tail, {}, 1);
    tail.restore(saved);
    expectNear(swing(posed, tail, {}, 1), next, 1e-5F);
    EXPECT_THROW(tail.restore(std::vector<float>{1.0F}), std::invalid_argument);

    static_cast<void>(swing(posed, tail, raised, 1));
    tail.reset();
    expectNear(swing(posed, tail, {}, 1), {3.0F, 0.0F, 0.0F}, 1e-4F);
    EXPECT_FALSE(tail.isMoving());

    EXPECT_THROW(SpringBones3D(SpringBones3D::Settings{}), std::invalid_argument);
    EXPECT_THROW(SpringBones3D({.chains = {BoneChain3D("Shoulder", "Tip")}, .damping = -1.0F}), std::invalid_argument);
}

// The time of the frames of a display wavers around the longest step of the springs, so some frames run as one step and others as two, which never gives the swing a push.
TEST_F(SkeletonModifier3DTest, SwingsSpringBonesAlikeOverEvenAndUnevenFrames) {
    Posed even(arm());
    Posed uneven(arm());
    const SpringBones3D::Settings settings{.chains = {BoneChain3D("Shoulder", "Tip")}, .damping = 2.0F};
    SpringBones3D first(settings);
    SpringBones3D second(settings);
    first.bind(even.pose.getSkeleton());
    second.bind(uneven.pose.getSkeleton());
    static_cast<void>(swing(even, first, {}, 1));
    static_cast<void>(swing(uneven, second, {}, 1));

    // The character steps up a little, and the arm sways after it.
    const math::Transform3D raised{.position = {0.0F, 0.2F, 0.0F}};
    for (int frame = 0; frame < 30; ++frame) {
        const math::Vec3 tip = swing(even, first, raised, 2);
        static_cast<void>(swing(uneven, second, raised, 1, 0.0165F));
        const math::Vec3 other = swing(uneven, second, raised, 1, 2.0F / 60.0F - 0.0165F);
        ASSERT_LT(math::Vec3::distance(tip, other), 0.1F) << frame;
    }
}

TEST_F(SkeletonModifier3DTest, StandsTheFeetOnTheGroundAndDropsTheHipsForTheLowestFoot) {
    Posed posed(leg());
    FootPlacement3D feet({.legs = {{.upper = "Hip", .middle = "Knee", .end = "Foot", .pole = {0.0F, 0.0F, 1.0F}}}, .hips = "Hip", .smoothing = 0.0F});
    feet.bind(posed.pose.getSkeleton());

    // A step raises the foot onto it with the knee bent forward, and the hips stay.
    Plane step;
    step.point = {0.0F, 0.2F, 0.0F};
    expectNear(stand(posed, feet, step, 2, 1), {0.0F, 0.2F, 0.0F}, 1e-3F);
    expectNear(posed.positionOf(0), {0.0F, 1.0F, 0.0F}, 1e-4F);
    EXPECT_GT(posed.positionOf(1).z, 0.1F);

    // A hollow drops the hips so the straight leg still reaches the ground.
    Plane hollow;
    hollow.point = {0.0F, -0.2F, 0.0F};
    expectNear(stand(posed, feet, hollow, 2, 1), {0.0F, -0.2F, 0.0F}, 1e-3F);
    expectNear(posed.positionOf(0), {0.0F, 0.8F, 0.0F}, 1e-4F);

    // A slope turns the foot to lie on it.
    Plane slope;
    slope.normal = math::Vec3{0.0F, 1.0F, 0.3F}.getNormalized();
    static_cast<void>(stand(posed, feet, slope, 2, 1));
    expectNear(posed.view().getModelTransform(2).rotation.rotate(math::Vec3::up()), slope.normal, 1e-3F);
}

TEST_F(SkeletonModifier3DTest, EasesTheFeetOntoTheGroundAndKeepsTheirPlaceInTheSnapshots) {
    Posed posed(leg());
    FootPlacement3D feet({.legs = {{.upper = "Hip", .middle = "Knee", .end = "Foot", .pole = {0.0F, 0.0F, 1.0F}}}});
    feet.bind(posed.pose.getSkeleton());
    Plane step;
    step.point = {0.0F, 0.2F, 0.0F};

    // The first update places the foot at once, and a later change of the ground eases in over the smoothing.
    expectNear(stand(posed, feet, step, 2, 1), {0.0F, 0.2F, 0.0F}, 1e-3F);
    Plane higher;
    higher.point = {0.0F, 0.3F, 0.0F};
    const float eased = stand(posed, feet, higher, 2, 1).y;
    EXPECT_GT(eased, 0.2F);
    EXPECT_LT(eased, 0.25F);
    EXPECT_TRUE(feet.isMoving());
    EXPECT_NEAR(stand(posed, feet, higher, 2, 300).y, 0.3F, 1e-3F);
    EXPECT_FALSE(feet.isMoving());

    // The snapshots take the place of the foot back, and a reset forgets it.
    std::vector<float> saved;
    feet.save(saved);
    static_cast<void>(stand(posed, feet, step, 2, 5));
    feet.restore(saved);
    EXPECT_NEAR(stand(posed, feet, higher, 2, 1).y, 0.3F, 1e-3F);
    EXPECT_THROW(feet.restore(std::vector<float>{1.0F}), std::invalid_argument);

    // Without ground under it, a foot keeps the place the clips gave it.
    feet.reset();
    posed.pose.setRest();
    ModifierPose3D bare = posed.view();
    feet.apply(bare);
    expectNear(posed.positionOf(2), {0.0F, 0.0F, 0.0F}, 1e-3F);

    EXPECT_THROW(FootPlacement3D(FootPlacement3D::Settings{}), std::invalid_argument);
    EXPECT_THROW(FootPlacement3D({.legs = {{.upper = "Hip", .middle = "Knee", .end = "Foot"}}, .depth = -1.0F}), std::invalid_argument);
}

TEST_F(SkeletonModifier3DTest, MovesTheHandOfAnAvatarAsXrTracksTheHandOfThePerson) {
    using Joint = xr::Hand::Joint;
    Posed posed(hand());
    TrackedHand3D tracked({.bones = {{Joint::Wrist, "Wrist"}, {Joint::IndexProximal, "IndexProximal"}, {Joint::IndexIntermediate, "IndexIntermediate"}}});
    tracked.bind(posed.pose.getSkeleton());

    // The person holds the hand flat along negative z, as the joints of XR look, with the last joint of the index bent down.
    xr::Hand person;
    person.handedness = xr::SessionClient::Handedness::Left;
    person.tracked = true;
    place(person, Joint::Wrist, {1.0F, 1.0F, 0.0F});
    place(person, Joint::MiddleProximal, {1.0F, 1.0F, -0.1F});
    place(person, Joint::IndexProximal, {1.0F, 1.0F, -0.1F});
    place(person, Joint::IndexIntermediate, {1.0F, 1.0F, -0.14F}, math::Quat::fromAxisAngle({1.0F, 0.0F, 0.0F}, -math::Math::kPi / 2.0F));
    place(person, Joint::IndexDistal, {1.0F, 0.98F, -0.14F});
    const std::array<xr::Hand, 1> hands{person};

    ModifierPose3D moved(posed.pose, posed.room, math::Transform3D{}, 1.0F / 60.0F, {.hands = hands});
    tracked.apply(moved);
    expectNear(posed.positionOf(0), {1.0F, 1.0F, 0.0F}, 1e-4F);
    expectNear(posed.positionOf(1), {1.0F, 1.0F, -0.1F}, 1e-4F);
    expectNear(posed.view().getModelTransform(2).rotation.rotate({1.0F, 0.0F, 0.0F}), {0.0F, -1.0F, 0.0F}, 1e-4F);
    expectNear(posed.view().getModelTransform(2).rotation.rotate({0.0F, 1.0F, 0.0F}), {0.0F, 0.0F, -1.0F}, 1e-4F);
    expectNear(posed.positionOf(3), {1.0F, 0.97F, -0.14F}, 1e-4F);

    // The other hand of the person moves nothing.
    Posed untouched(hand());
    TrackedHand3D right({.hand = xr::SessionClient::Handedness::Right, .bones = {{Joint::Wrist, "Wrist"}}});
    right.bind(untouched.pose.getSkeleton());
    ModifierPose3D still(untouched.pose, untouched.room, math::Transform3D{}, 1.0F / 60.0F, {.hands = hands});
    right.apply(still);
    expectNear(untouched.positionOf(1), {0.1F, 0.0F, 0.0F}, 1e-6F);

    EXPECT_THROW(TrackedHand3D({.bones = {{Joint::IndexProximal, "IndexProximal"}}}), std::invalid_argument);
    EXPECT_THROW(TrackedHand3D({.bones = {{Joint::Wrist, "Wrist"}, {Joint::IndexTip, "IndexEnd"}}}), std::invalid_argument);
    EXPECT_THROW(TrackedHand3D({.hand = xr::SessionClient::Handedness::None, .bones = {{Joint::Wrist, "Wrist"}}}), std::invalid_argument);
    TrackedHand3D twice({.bones = {{Joint::Wrist, "Wrist"}, {Joint::IndexProximal, "Wrist"}}});
    EXPECT_THROW(twice.bind(posed.pose.getSkeleton()), std::invalid_argument);
}

TEST_F(SkeletonModifier3DTest, MovesTheBodyOfAnAvatarAsXrTracksTheBodyOfThePerson) {
    using Joint = xr::Body::Joint;
    Posed posed(avatar());
    TrackedBody3D tracked({.bones = {{Joint::Hips, "Hips"}, {Joint::Head, "Head"}, {Joint::LeftUpperArm, "Arm"}, {Joint::LeftLowerArm, "ForeArm"}, {Joint::LeftHand, "Hand"}}});
    tracked.bind(posed.pose.getSkeleton());

    // A person in the pose of a T looks along negative z, so the avatar turns around, and its arm rises from its rest to the side.
    xr::Body person;
    person.tracked = true;
    place(person, Joint::Hips, {0.0F, 0.9F, -1.0F});
    place(person, Joint::LeftUpperArm, {-0.2F, 1.4F, -1.0F});
    place(person, Joint::LeftLowerArm, {-0.5F, 1.4F, -1.0F});
    const float length = std::sqrt(0.08F);
    ModifierPose3D stretched(posed.pose, posed.room, math::Transform3D{}, 1.0F / 60.0F, {.body = &person});
    tracked.apply(stretched);
    expectNear(posed.positionOf(0), {0.0F, 0.9F, -1.0F}, 1e-4F);
    expectNear(posed.forwardOf(0), {0.0F, 0.0F, -1.0F}, 1e-4F);
    expectNear(posed.positionOf(2), {-0.2F, 1.4F, -1.0F}, 1e-4F);
    expectNear(posed.positionOf(4), {-0.2F - 2.0F * length, 1.4F, -1.0F}, 1e-4F);

    // The person lets the arm hang, which the bones of the avatar follow in their own lengths, while a guess of the runtime moves nothing.
    const math::Quat down = math::Quat::fromAxisAngle({0.0F, 0.0F, 1.0F}, math::Math::kPi / 2.0F);
    place(person, Joint::LeftUpperArm, {}, down);
    place(person, Joint::LeftLowerArm, {}, down);
    place(person, Joint::Head, {}, math::Quat::fromAxisAngle(math::Vec3::up(), 1.0F), 0.1F);
    TrackedBody3D sure({.bones = tracked.getSettings().bones, .scale = 2.0F, .minConfidence = 0.5F});
    sure.bind(posed.pose.getSkeleton());
    posed.pose.setRest();
    ModifierPose3D hanging(posed.pose, posed.room, math::Transform3D{}, 1.0F / 60.0F, {.body = &person});
    sure.apply(hanging);
    expectNear(posed.positionOf(0), {0.0F, 1.8F, -2.0F}, 1e-4F);
    expectNear(posed.positionOf(4), {-0.2F, 2.3F - 2.0F * length, -2.0F}, 1e-4F);
    expectNear(posed.forwardOf(1), {0.0F, 0.0F, -1.0F}, 1e-4F);

    // A body that nobody tracks leaves the pose of the clips.
    person.tracked = false;
    posed.pose.setRest();
    ModifierPose3D still(posed.pose, posed.room, math::Transform3D{}, 1.0F / 60.0F, {.body = &person});
    tracked.apply(still);
    expectNear(posed.positionOf(0), {0.0F, 1.0F, 0.0F}, 1e-6F);

    EXPECT_THROW(TrackedBody3D({}), std::invalid_argument);
    EXPECT_THROW(TrackedBody3D({.bones = {{Joint::Hips, "Hips"}}, .forward = {0.0F, 1.0F, 0.0F}}), std::invalid_argument);
    EXPECT_THROW(TrackedBody3D({.bones = {{Joint::Hips, "Hips"}}, .scale = 0.0F}), std::invalid_argument);
    EXPECT_THROW(TrackedBody3D({.bones = {{Joint::Hips, "Hips"}}, .minConfidence = 1.5F}), std::invalid_argument);
    TrackedBody3D missing({.bones = {{Joint::Hips, "Pelvis"}}});
    EXPECT_THROW(missing.bind(posed.pose.getSkeleton()), std::invalid_argument);
    TrackedBody3D twice({.bones = {{Joint::Hips, "Hips"}, {Joint::Spine, "Hips"}}});
    EXPECT_THROW(twice.bind(posed.pose.getSkeleton()), std::invalid_argument);
}

TEST_F(SkeletonModifier3DTest, MovesTheBonesOfAFaceByTheExpressionsAndTheHeadThatXrTracks) {
    using Expression = xr::Face::Expression;
    Posed posed(neck());
    TrackedFace3D tracked({.drives = {{.expression = Expression::JawOpen, .bone = "Prop", .axis = {1.0F, 0.0F, 0.0F}, .angle = 0.4F, .offset = {0.0F, -0.02F, 0.0F}}}, .head = "Head", .minConfidence = 0.5F});
    tracked.bind(posed.pose.getSkeleton());

    // The person opens the mouth halfway and looks to the left, which is along negative x for a person who looks along negative z.
    xr::Face person;
    person.tracked = true;
    person.upperConfidence = 1.0F;
    person.lowerConfidence = 1.0F;
    person.weights[static_cast<std::size_t>(Expression::JawOpen)] = 0.5F;
    person.location = {.tracked = true, .pose = {.position = {}, .orientation = math::Quat::fromAxisAngle(math::Vec3::up(), math::Math::kPi / 2.0F)}};
    ModifierPose3D moved(posed.pose, posed.room, math::Transform3D{}, 1.0F / 60.0F, {.face = &person});
    tracked.apply(moved);
    expectNear(posed.positionOf(2), {0.0F, 1.49F, 1.0F}, 1e-4F);
    expectNear(posed.forwardOf(2), {0.0F, -std::sin(0.2F), std::cos(0.2F)}, 1e-4F);
    expectNear(posed.forwardOf(1), {-1.0F, 0.0F, 0.0F}, 1e-4F);

    // A half of the face that the runtime only guesses leaves its bones as the clips wrote them.
    person.lowerConfidence = 0.2F;
    posed.pose.setRest();
    ModifierPose3D guessed(posed.pose, posed.room, math::Transform3D{}, 1.0F / 60.0F, {.face = &person});
    tracked.apply(guessed);
    expectNear(posed.positionOf(2), {0.0F, 1.5F, 1.0F}, 1e-6F);

    // A head that its rig stretches along one axis moves its bones by the offsets of the drives in the space of the skeleton.
    Posed stretched(std::make_shared<const Skeleton3D>(std::vector<Skeleton3D::Bone>{
        {.name = "Head", .rest = {.scale = {1.0F, 2.0F, 1.0F}}},
        {.name = "Prop", .parent = 0, .rest = {.position = {0.0F, 0.0F, 1.0F}}},
    }));
    TrackedFace3D jaw({.drives = {{.expression = Expression::JawOpen, .bone = "Prop", .axis = {1.0F, 0.0F, 0.0F}, .angle = 0.4F, .offset = {0.0F, -0.02F, 0.0F}}}});
    jaw.bind(stretched.pose.getSkeleton());
    person.lowerConfidence = 1.0F;
    ModifierPose3D opened(stretched.pose, stretched.room, math::Transform3D{}, 1.0F / 60.0F, {.face = &person});
    jaw.apply(opened);
    expectNear(stretched.positionOf(1), {0.0F, -0.01F, 1.0F}, 1e-4F);

    EXPECT_THROW(TrackedFace3D({}), std::invalid_argument);
    EXPECT_THROW(TrackedFace3D({.drives = {{.bone = "Head", .axis = {}}}}), std::invalid_argument);
    EXPECT_THROW(TrackedFace3D({.head = "Head", .minConfidence = -0.1F}), std::invalid_argument);
    TrackedFace3D missing({.head = "Skull"});
    EXPECT_THROW(missing.bind(posed.pose.getSkeleton()), std::invalid_argument);
}

TEST_F(SkeletonModifier3DTest, SharesTheTurnOfALookAmongItsBonesWithinItsLargestAngle) {
    Posed posed(neck());
    LookAt3D look({.bones = {"Neck", "Head"}});
    posed.run(look, {5.0F, 1.7F, 0.0F});

    // The head faces the target, and the neck took half of the turn.
    expectNear(posed.forwardOf(1), {1.0F, 0.0F, 0.0F}, 1e-3F);
    expectNear(posed.forwardOf(0), {0.707107F, 0.0F, 0.707107F}, 1e-3F);

    Posed held(neck());
    LookAt3D glance({.bones = {"Head"}, .maxAngle = math::Math::kPi / 4.0F});
    held.run(glance, {5.0F, 1.7F, 0.0F});
    expectNear(held.forwardOf(1), {0.707107F, 0.0F, 0.707107F}, 1e-3F);
}

TEST_F(SkeletonModifier3DTest, CopiesTheTransformOfABoneOrOfItsTarget) {
    Posed posed(neck());
    CopyTransform3D onHead({.bone = "Prop", .source = "Head"});
    posed.run(onHead, {});
    expectNear(posed.positionOf(2), {0.0F, 1.7F, 0.0F}, 1e-4F);

    CopyTransform3D inHand({.bone = "Prop"});
    posed.run(inHand, {3.0F, 0.0F, 0.0F});
    expectNear(posed.positionOf(2), {3.0F, 0.0F, 0.0F}, 1e-4F);

    // A bone under one that a clip scaled to zero to hide it keeps the pose of the clip.
    posed.pose.getLocalTransforms()[0].scale = {0.0F, 0.0F, 0.0F};
    const math::Vec3 held = posed.pose.getLocalTransforms()[2].position;
    posed.run(inHand, {1.0F, 2.0F, 0.0F});
    expectNear(posed.pose.getLocalTransforms()[2].position, held, 1e-6F);
}

// The prop of a character that a negative scale mirrors points where its target points, one that copies a mirrored bone faces where that bone shows, and a bone under a mirrored one turns by the turn that a modifier asks for.
TEST_F(SkeletonModifier3DTest, FollowsATargetOnAMirroredCharacter) {
    constexpr math::Quat kUneven{0.1F, 0.5F, 0.7F, 0.5F};
    for (const math::Vec3 mirror : {math::Vec3{-1.0F, 1.0F, 1.0F}, math::Vec3{1.0F, -1.0F, 1.0F}, math::Vec3{1.0F, 1.0F, -1.0F}}) {
        Posed posed(neck());
        const math::Transform3D character = math::Transform3D{{2.0F, 0.0F, 1.0F}, kUneven, mirror}.foldMirrors();
        const math::Transform3D target{{3.0F, 1.0F, 0.0F}, math::Quat::fromAxisAngle(math::Vec3::up(), 0.9F)};
        CopyTransform3D inHand({.bone = "Prop"});
        inHand.bind(posed.pose.getSkeleton());
        inHand.setTarget({.transform = target});
        ModifierPose3D followed(posed.pose, posed.room, character, 1.0F / 60.0F);
        inHand.apply(followed);
        const math::Mat4 drawn = character.toMatrix() * followed.getModelTransform(2).toMatrix();
        expectNear(drawn.getTranslation(), target.position, 1e-4F);
        expectNear(drawn.applyVector(math::Vec3::forward()), target.applyVector(math::Vec3::forward()), 1e-4F);
        expectNear(drawn.applyVector(math::Vec3::up()), target.applyVector(math::Vec3::up()), 1e-4F);

        for (const std::size_t mirrored : {std::size_t{1}, std::size_t{2}}) {
            Posed copied(neck());
            copied.pose.getLocalTransforms()[1].rotation = kUneven;
            copied.pose.getLocalTransforms()[mirrored].scale = mirror;
            const math::Transform3D shown = copied.view().getModelTransform(1);
            CopyTransform3D asHead({.bone = "Prop", .source = "Head", .position = false});
            copied.run(asHead, {});
            const math::Transform3D prop = copied.view().getModelTransform(2);
            expectNear(prop.applyVector(math::Vec3::forward()), shown.applyVector(math::Vec3::forward()), 1e-4F);
            expectNear(prop.applyVector(math::Vec3::up()), shown.applyVector(math::Vec3::up()), 1e-4F);
        }

        Posed bent(neck());
        bent.pose.getLocalTransforms()[0].scale = mirror;
        ModifierPose3D turned = bent.view();
        const math::Vec3 before = turned.getModelTransform(1).applyVector(math::Vec3::forward());
        turned.rotateModel(1, kUneven);
        expectNear(turned.getModelTransform(1).applyVector(math::Vec3::forward()), kUneven.rotate(before), 1e-4F);
    }
}

TEST_F(SkeletonModifier3DTest, ConvertsAPartOfOneBoneIntoAPartOfAnother) {
    Posed posed(arm());
    ConvertTransform3D gauge({
        .source = "Elbow",
        .bone = "Wrist",
        .from = {.part = ConvertTransform3D::Part::Position, .axis = ConvertTransform3D::Axis::Y, .min = 0.0F, .max = 1.0F},
        .to = {.part = ConvertTransform3D::Part::Rotation, .axis = ConvertTransform3D::Axis::Z, .min = 0.0F, .max = math::Math::kHalfPi},
    });
    gauge.bind(posed.pose.getSkeleton());

    // Half of the range of the source turns the bone by half of its range, and a source past its range holds the end of it.
    posed.pose.getLocalTransforms()[1].position.y = 0.5F;
    ModifierPose3D halfway = posed.view();
    gauge.apply(halfway);
    EXPECT_NEAR(posed.pose.getLocalTransforms()[2].rotation.getTwistAngle({0.0F, 0.0F, 1.0F}), math::Math::kPi / 4.0F, 1e-4F);

    posed.pose.getLocalTransforms()[1].position.y = 3.0F;
    ModifierPose3D past = posed.view();
    gauge.apply(past);
    EXPECT_NEAR(posed.pose.getLocalTransforms()[2].rotation.getTwistAngle({0.0F, 0.0F, 1.0F}), math::Math::kHalfPi, 1e-4F);
}

TEST_F(SkeletonModifier3DTest, KeepsJointsWithinTheirSwingAndTwist) {
    Posed posed(arm());
    LimitRotation3D limit({.bones = {{"Elbow", JointLimit3D{.cone = 0.2F, .minTwist = -0.1F, .maxTwist = 0.1F}}}});
    limit.bind(posed.pose.getSkeleton());
    const math::Quat bent = math::Quat::fromAxisAngle({0.0F, 0.0F, 1.0F}, 1.0F) * math::Quat::fromAxisAngle(math::Vec3::right(), 0.5F);
    posed.pose.getLocalTransforms()[1].rotation = bent;

    ModifierPose3D moved = posed.view();
    limit.apply(moved);
    const math::Quat::SwingTwist parts = posed.pose.getLocalTransforms()[1].rotation.getSwingTwist(math::Vec3::right());
    EXPECT_NEAR(parts.swing.getAngle(), 0.2F, 1e-3F);
    EXPECT_NEAR(posed.pose.getLocalTransforms()[1].rotation.getTwistAngle(math::Vec3::right()), 0.1F, 1e-3F);
}

TEST_F(SkeletonModifier3DTest, TurnsJointsNoFasterThanTheirLargestSpeedAndKeepsWhatItCaughtUpTo) {
    Posed posed(arm());
    LimitAngularVelocity3D limit({.bones = {"Elbow"}, .maxSpeed = 6.0F});
    limit.bind(posed.pose.getSkeleton());
    ModifierPose3D first = posed.view();
    limit.apply(first);
    EXPECT_FALSE(limit.isMoving());

    // A turn of a whole radian in one update of a sixtieth of a second moves the joint a tenth of a radian, and the limit moves on until it caught up.
    const math::Quat turned = math::Quat::fromAxisAngle({0.0F, 0.0F, 1.0F}, 1.0F);
    posed.pose.getLocalTransforms()[1].rotation = turned;
    ModifierPose3D second = posed.view();
    limit.apply(second);
    EXPECT_NEAR(posed.pose.getLocalTransforms()[1].rotation.getAngle(), 0.1F, 1e-3F);
    EXPECT_TRUE(limit.isMoving());

    std::vector<float> saved;
    limit.save(saved);
    ASSERT_EQ(saved.size(), 5U);
    posed.pose.getLocalTransforms()[1].rotation = turned;
    ModifierPose3D third = posed.view();
    limit.apply(third);
    EXPECT_NEAR(posed.pose.getLocalTransforms()[1].rotation.getAngle(), 0.2F, 1e-3F);

    limit.restore(saved);
    posed.pose.getLocalTransforms()[1].rotation = turned;
    ModifierPose3D again = posed.view();
    limit.apply(again);
    EXPECT_NEAR(posed.pose.getLocalTransforms()[1].rotation.getAngle(), 0.2F, 1e-3F);
    EXPECT_THROW(limit.restore(std::vector<float>{1.0F}), std::invalid_argument);

    // A reset takes the pose as it is.
    limit.reset();
    posed.pose.getLocalTransforms()[1].rotation = math::Quat::identity();
    ModifierPose3D jumped = posed.view();
    limit.apply(jumped);
    EXPECT_NEAR(posed.pose.getLocalTransforms()[1].rotation.getAngle(), 0.0F, 1e-4F);
    EXPECT_FALSE(limit.isMoving());
}

TEST_F(SkeletonModifier3DTest, SpreadsTheTwistOfABoneOverTheBonesAlongIt) {
    Posed posed(arm());
    TwistDistribution3D twist({.source = "Wrist", .bones = {"Elbow"}, .shares = {0.5F}, .unwindSource = true});
    twist.bind(posed.pose.getSkeleton());
    posed.pose.getLocalTransforms()[2].rotation = math::Quat::fromAxisAngle(math::Vec3::right(), 1.0F);

    // The forearm takes half of the twist of the wrist, which keeps the other half.
    ModifierPose3D moved = posed.view();
    twist.apply(moved);
    EXPECT_NEAR(posed.pose.getLocalTransforms()[1].rotation.getTwistAngle(math::Vec3::right()), 0.5F, 1e-4F);
    EXPECT_NEAR(posed.pose.getLocalTransforms()[2].rotation.getTwistAngle(math::Vec3::right()), 0.5F, 1e-4F);
    EXPECT_THROW(TwistDistribution3D({.source = "Wrist", .bones = {"Elbow"}, .shares = {0.5F, 0.5F}}), std::invalid_argument);
}

TEST_F(SkeletonModifier3DTest, MovesModelTransformsFromTheLowestBoneThatChanged) {
    Posed posed(arm());
    ModifierPose3D pose = posed.view();
    expectNear(pose.getModelTransform(3).position, {3.0F, 0.0F, 0.0F}, 1e-5F);

    // A turn of the elbow carries the bones under it, and setting a model transform keeps the parent as it is.
    pose.rotateModel(1, math::Quat::fromAxisAngle({0.0F, 0.0F, 1.0F}, math::Math::kHalfPi));
    expectNear(pose.getModelTransform(3).position, {1.0F, 2.0F, 0.0F}, 1e-5F);
    pose.setModelTransform(3, {.position = {4.0F, 4.0F, 0.0F}});
    expectNear(pose.getModelTransform(3).position, {4.0F, 4.0F, 0.0F}, 1e-5F);
    expectNear(pose.getModelTransform(2).position, {1.0F, 1.0F, 0.0F}, 1e-5F);
    expectNear(pose.getBoneAxis(1), math::Vec3::right(), 1e-5F);
    EXPECT_THROW(static_cast<void>(pose.getModelTransform(4)), std::out_of_range);

    // A target in the world reaches the modifier in the space of the skeleton.
    std::vector<math::Transform3D> room(4);
    const ModifierPose3D placed(posed.pose, room, {.position = {10.0F, 0.0F, 0.0F}}, 0.0F);
    expectNear(placed.resolve({.transform = {.position = {12.0F, 1.0F, 0.0F}}}).position, {2.0F, 1.0F, 0.0F}, 1e-5F);
}

TEST_F(SkeletonModifier3DTest, MakesModifiersByTheKindThatADescriptionNames) {
    SkeletonModifiers3D kinds;
    static_cast<void>(kinds.add("twoBone", &TwoBoneIk3D::read));
    static_cast<void>(kinds.add("lookAt", &LookAt3D::read));

    const core::Json description = core::Json::parse(R"({"kind": "twoBone", "upper": "Hip", "middle": "Knee", "end": "Foot", "pole": [0, 0, 1]})");
    const std::shared_ptr<SkeletonModifier3D> made = kinds.make(core::JsonReader(description, "leg.json"));
    ASSERT_NE(std::dynamic_pointer_cast<TwoBoneIk3D>(made), nullptr);
    EXPECT_EQ(std::dynamic_pointer_cast<TwoBoneIk3D>(made)->getSettings().middle, "Knee");

    // The kinds of the body and the face of XR read their joints and expressions by name.
    static_cast<void>(kinds.add("trackedBody", &TrackedBody3D::read));
    static_cast<void>(kinds.add("trackedFace", &TrackedFace3D::read));
    const core::Json body = core::Json::parse(R"({"kind": "trackedBody", "bones": {"hips": "Hips", "leftUpperArm": "Arm"}, "scale": 1.1, "move": false})");
    const auto person = std::dynamic_pointer_cast<TrackedBody3D>(kinds.make(core::JsonReader(body, "body.json")));
    ASSERT_NE(person, nullptr);
    EXPECT_EQ(person->getSettings().bones.at(xr::Body::Joint::LeftUpperArm), "Arm");
    EXPECT_FALSE(person->getSettings().move);
    const core::Json face = core::Json::parse(R"({"kind": "trackedFace", "drives": [{"expression": "eyeBlinkLeft", "bone": "Lid", "angle": 0.6}]})");
    const auto smile = std::dynamic_pointer_cast<TrackedFace3D>(kinds.make(core::JsonReader(face, "face.json")));
    ASSERT_NE(smile, nullptr);
    ASSERT_EQ(smile->getSettings().drives.size(), 1U);
    EXPECT_EQ(smile->getSettings().drives[0].expression, xr::Face::Expression::EyeBlinkLeft);
    const core::Json wings = core::Json::parse(R"({"kind": "trackedBody", "bones": {"wing": "Wing"}})");
    EXPECT_THROW(static_cast<void>(kinds.make(core::JsonReader(wings, "body.json"))), std::invalid_argument);

    // A kind that nothing added names the kinds there are, and a key that the kind does not take is refused.
    const core::Json unknown = core::Json::parse(R"({"kind": "spring"})");
    EXPECT_THROW(static_cast<void>(kinds.make(core::JsonReader(unknown, "leg.json"))), std::invalid_argument);
    const core::Json extra = core::Json::parse(R"({"kind": "lookAt", "bones": ["Head"], "speed": 2})");
    EXPECT_THROW(static_cast<void>(kinds.make(core::JsonReader(extra, "leg.json"))), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(kinds.add("lookAt", &LookAt3D::read)), std::invalid_argument);

    // A kind lasts as long as its connection and its owner.
    core::LifetimeSource owner;
    core::Connection spring = kinds.add("spring", &LookAt3D::read, owner.getLifetime());
    EXPECT_EQ(kinds.getKinds(), (std::vector<std::string>{"lookAt", "spring", "trackedBody", "trackedFace", "twoBone"}));
    spring.disconnect();
    EXPECT_FALSE(kinds.has("spring"));
    kinds.add("spring", &LookAt3D::read, owner.getLifetime());
    owner.end();
    EXPECT_FALSE(kinds.has("spring"));
}

} // namespace haylen::animation3d
