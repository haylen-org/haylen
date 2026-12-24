#include <gtest/gtest.h>

#include <cstddef>
#include <memory>
#include <numbers>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/3d/animation/BoneMap3D.hpp"
#include "haylen/3d/animation/Clip3D.hpp"
#include "haylen/3d/animation/Pose3D.hpp"
#include "haylen/3d/animation/PoseSampler3D.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::animation3d {

// Maps humanoid skeletons to the profile and moves clips between a tall skeleton in a T-pose that faces ahead and a short one in an A-pose that faces to the side, with other names and other bone axes.
class BoneMap3DTest : public ::testing::Test {
  protected:
    static constexpr float kTolerance = 1e-4F;

    [[nodiscard]] static math::Quat turn(math::Vec3 axis, float degrees) {
        return math::Quat::fromAxisAngle(axis, degrees * std::numbers::pi_v<float> / 180.0F);
    }

    [[nodiscard]] static Skeleton3D::Bone bone(std::string name, std::optional<std::size_t> parent, math::Vec3 position, math::Quat rotation = {}) {
        return {.name = std::move(name), .parent = parent, .rest = {.position = position, .rotation = rotation}};
    }

    // A skeleton named by the profile, 1.8 meters tall with the hips 0.9 meters over the feet, below a root, with a finger and a tail.
    [[nodiscard]] static std::shared_ptr<const Skeleton3D> tallSkeleton() {
        return std::make_shared<const Skeleton3D>(std::vector<Skeleton3D::Bone>{
            bone("Armature", std::nullopt, {}),
            bone("hips", 0, {0.0F, 1.0F, 0.0F}),
            bone("spine", 1, {0.0F, 0.2F, 0.0F}),
            bone("head", 2, {0.0F, 0.5F, 0.0F}),
            bone("leftUpperArm", 2, {0.2F, 0.4F, 0.0F}),
            bone("leftLowerArm", 4, {0.3F, 0.0F, 0.0F}),
            bone("leftHand", 5, {0.3F, 0.0F, 0.0F}),
            bone("rightUpperArm", 2, {-0.2F, 0.4F, 0.0F}),
            bone("rightLowerArm", 7, {-0.3F, 0.0F, 0.0F}),
            bone("rightHand", 8, {-0.3F, 0.0F, 0.0F}),
            bone("leftUpperLeg", 1, {0.1F, 0.0F, 0.0F}),
            bone("leftLowerLeg", 10, {0.0F, -0.45F, 0.0F}),
            bone("leftFoot", 11, {0.0F, -0.45F, 0.0F}),
            bone("rightUpperLeg", 1, {-0.1F, 0.0F, 0.0F}),
            bone("rightLowerLeg", 13, {0.0F, -0.45F, 0.0F}),
            bone("rightFoot", 14, {0.0F, -0.45F, 0.0F}),
            bone("leftIndexProximal", 6, {0.05F, 0.0F, 0.0F}),
            bone("tail", 1, {0.0F, 0.0F, -0.1F}),
        });
    }

    // A skeleton half as tall, whose hips turn it to face along x and whose arms hang down at 45 degrees along their own x axes.
    [[nodiscard]] static std::shared_ptr<const Skeleton3D> shortSkeleton() {
        return std::make_shared<const Skeleton3D>(std::vector<Skeleton3D::Bone>{
            bone("Pelvis", std::nullopt, {0.0F, 0.5F, 0.0F}, turn(math::Vec3::up(), 90.0F)),
            bone("Torso", 0, {0.0F, 0.1F, 0.0F}),
            bone("Skull", 1, {0.0F, 0.25F, 0.0F}),
            bone("ArmL", 1, {0.1F, 0.2F, 0.0F}, turn({0.0F, 0.0F, 1.0F}, -45.0F)),
            bone("ForearmL", 3, {0.15F, 0.0F, 0.0F}),
            bone("HandL", 4, {0.15F, 0.0F, 0.0F}),
            bone("ArmR", 1, {-0.1F, 0.2F, 0.0F}, turn({0.0F, 0.0F, 1.0F}, 45.0F)),
            bone("ForearmR", 6, {-0.15F, 0.0F, 0.0F}),
            bone("HandR", 7, {-0.15F, 0.0F, 0.0F}),
            bone("ThighL", 0, {0.05F, 0.0F, 0.0F}),
            bone("ShinL", 9, {0.0F, -0.225F, 0.0F}),
            bone("FootL", 10, {0.0F, -0.225F, 0.0F}),
            bone("ThighR", 0, {-0.05F, 0.0F, 0.0F}),
            bone("ShinR", 12, {0.0F, -0.225F, 0.0F}),
            bone("FootR", 13, {0.0F, -0.225F, 0.0F}),
        });
    }

    [[nodiscard]] static BoneMap3D shortMap() {
        using enum Humanoid3D::Bone;
        const std::vector<BoneMap3D::Entry> entries{
            {Hips, "Pelvis"}, {Spine, "Torso"}, {Head, "Skull"}, {LeftUpperArm, "ArmL"}, {LeftLowerArm, "ForearmL"}, {LeftHand, "HandL"}, {RightUpperArm, "ArmR"}, {RightLowerArm, "ForearmR"}, {RightHand, "HandR"}, {LeftUpperLeg, "ThighL"}, {LeftLowerLeg, "ShinL"}, {LeftFoot, "FootL"}, {RightUpperLeg, "ThighR"}, {RightLowerLeg, "ShinR"}, {RightFoot, "FootR"},
        };
        return BoneMap3D(shortSkeleton(), entries);
    }

    // The tall skeleton raises its left arm from the T-pose straight up over a second and steps two meters ahead, under a root that holds still.
    [[nodiscard]] static Clip3D raise(std::vector<Track3D> extra = {}) {
        const math::Quat up = turn({0.0F, 0.0F, 1.0F}, 90.0F);
        std::vector<Track3D> tracks{
            Track3D({.target = "leftUpperArm", .property = "rotation", .type = Track3D::Type::Quat, .times = {0.0F, 1.0F}, .values = {0.0F, 0.0F, 0.0F, 1.0F, up.x, up.y, up.z, up.w}}),
            Track3D({.target = "hips", .property = "position", .type = Track3D::Type::Vec3, .times = {0.0F, 1.0F}, .values = {0.0F, 1.0F, 0.0F, 0.0F, 1.0F, 2.0F}}),
            Track3D({.target = "Armature", .property = "rotation", .type = Track3D::Type::Quat, .times = {0.0F}, .values = {0.0F, 0.0F, 0.0F, 1.0F}}),
            Track3D({.target = "Lamp", .property = "light.intensity", .times = {0.0F, 1.0F}, .values = {1.0F, 2.0F}}),
        };
        for (Track3D& track : extra) {
            tracks.push_back(std::move(track));
        }

        return Clip3D({.name = "raise", .tracks = std::move(tracks), .events = {{.time = 0.5F, .name = "half"}}});
    }

    // The places of the bones of the skeleton of a map in its own space when a clip plays at a time.
    [[nodiscard]] static std::vector<math::Vec3> places(const Clip3D& clip, const BoneMap3D& map, float time) {
        const PoseSampler3D sampler(std::make_shared<const Clip3D>(clip), map.getSkeletonPointer());
        Pose3D pose(map.getSkeletonPointer());
        std::vector<std::size_t> cursors(sampler.getBoundTrackCount());
        sampler.sample(time, pose.getLocalTransforms(), cursors);
        pose.computeModelMatrices();

        std::vector<math::Vec3> result;
        for (const math::Mat4& matrix : pose.getModelMatrices()) {
            result.push_back(matrix.getTranslation());
        }

        return result;
    }

    static void expectNear(math::Vec3 actual, math::Vec3 expected) {
        EXPECT_NEAR(actual.x, expected.x, kTolerance);
        EXPECT_NEAR(actual.y, expected.y, kTolerance);
        EXPECT_NEAR(actual.z, expected.z, kTolerance);
    }

    [[nodiscard]] static std::string retargetError(const Clip3D& clip, const BoneMap3D& from, const BoneMap3D& to, const Clip3D::Retargeting& options = {}) {
        try {
            static_cast<void>(clip.retargeted(from, to, options));
        } catch (const std::invalid_argument& error) {
            return error.what();
        }

        return {};
    }
};

TEST_F(BoneMap3DTest, MapsTheBonesNamedAfterTheProfileAndRefusesMapsThatBreakTheBody) {
    const BoneMap3D tallMap = BoneMap3D::byStandardNames(tallSkeleton());
    EXPECT_EQ(tallMap.getEntries().size(), 16U);
    EXPECT_EQ(tallMap.findBone(Humanoid3D::Bone::LeftHand), 6U);
    EXPECT_EQ(tallMap.findHumanoid(17), std::nullopt);
    EXPECT_TRUE(tallMap.hasBoneBelow(Humanoid3D::Bone::LeftHand));
    EXPECT_EQ(tallMap.findMappedParent(Humanoid3D::Bone::LeftUpperArm), Humanoid3D::Bone::Spine);

    using enum Humanoid3D::Bone;
    const std::vector<BoneMap3D::Entry> missing{{Hips, "Pelvis"}};
    EXPECT_THROW(static_cast<void>(BoneMap3D(shortSkeleton(), missing)), std::invalid_argument);

    const std::vector<BoneMap3D::Entry> unknown{{Hips, "Belly"}};
    EXPECT_THROW(static_cast<void>(BoneMap3D(shortSkeleton(), unknown)), std::invalid_argument);

    const std::vector<BoneMap3D::Entry> twice{{Hips, "Pelvis"}, {Spine, "Pelvis"}};
    EXPECT_THROW(static_cast<void>(BoneMap3D(shortSkeleton(), twice)), std::invalid_argument);

    const std::vector<BoneMap3D::Entry> crossed{
        {Hips, "Pelvis"}, {Spine, "Torso"}, {Head, "Skull"}, {LeftUpperArm, "ArmL"}, {LeftLowerArm, "ForearmL"}, {LeftHand, "HandR"}, {RightUpperArm, "ArmR"}, {RightLowerArm, "ForearmR"}, {RightHand, "HandL"}, {LeftUpperLeg, "ThighL"}, {LeftLowerLeg, "ShinL"}, {LeftFoot, "FootL"}, {RightUpperLeg, "ThighR"}, {RightLowerLeg, "ShinR"}, {RightFoot, "FootR"},
    };
    try {
        static_cast<void>(BoneMap3D(shortSkeleton(), crossed));
        FAIL() << "A hand under the other arm must fail.";
    } catch (const std::invalid_argument& error) {
        EXPECT_STREQ(error.what(), "The bone map gives \"leftHand\" the bone \"HandR\", which does not stand below the bone \"ForearmL\" of \"leftLowerArm\" in the skeleton.");
    }
}

TEST_F(BoneMap3DTest, MovesAClipToASkeletonOfOtherRestPosesAxesAndProportions) {
    const BoneMap3D tallMap = BoneMap3D::byStandardNames(tallSkeleton());
    const BoneMap3D smallMap = shortMap();
    const Clip3D moved = raise().retargeted(tallMap, smallMap, {.framesPerSecond = 10.0F, .ignoredBones = {"leftIndexProximal"}});
    EXPECT_EQ(moved.getName(), "raise");
    EXPECT_FLOAT_EQ(moved.getDuration(), 1.0F);
    ASSERT_EQ(moved.getEvents().size(), 1U);
    EXPECT_TRUE(moved.findTrack("Lamp", "light.intensity").has_value());
    EXPECT_TRUE(moved.findTrack("Pelvis", "position").has_value());
    ASSERT_TRUE(moved.findTrack("ArmL", "rotation").has_value());
    EXPECT_EQ(moved.getTracks()[*moved.findTrack("ArmL", "rotation")].getKeyCount(), 11U);
    EXPECT_FALSE(moved.findTrack("Armature", "rotation").has_value());

    // The short skeleton faces along x, so its left points along -z, and its arm leaves its A-pose for the T-pose of the clip.
    const std::vector<math::Vec3> start = places(moved, smallMap, 0.0F);
    expectNear((start[5] - start[3]).getNormalized(), {0.0F, 0.0F, -1.0F});
    expectNear((start[8] - start[6]).getNormalized(), {0.0F, 0.0F, 1.0F});
    expectNear(start[0], {0.0F, 0.5F, 0.0F});
    EXPECT_NEAR((start[5] - start[3]).getLength(), 0.3F, kTolerance);

    // The arm points up, and the hips step half the two meters ahead, along the x that the short skeleton faces.
    const std::vector<math::Vec3> end = places(moved, smallMap, 1.0F);
    expectNear((end[5] - end[3]).getNormalized(), {0.0F, 1.0F, 0.0F});
    expectNear((end[8] - end[6]).getNormalized(), {0.0F, 0.0F, 1.0F});
    expectNear(end[0], {1.0F, 0.5F, 0.0F});

    // Back on the tall skeleton, the clip stands as the clip of the tall skeleton stands.
    const Clip3D back = moved.retargeted(smallMap, tallMap, {.framesPerSecond = 10.0F});
    const std::vector<math::Vec3> original = places(raise(), tallMap, 1.0F);
    const std::vector<math::Vec3> returned = places(back, tallMap, 1.0F);
    for (std::size_t index = 1; index < 16; ++index) {
        expectNear(returned[index], original[index]);
    }
}

// The last of the frames of a clip of more than a minute lies on its end once both round to a float.
TEST_F(BoneMap3DTest, MovesALongClipThatEndsOnAFrame) {
    const float end = 1928.0F / 30.0F;
    std::vector<Track3D> fade;
    fade.push_back(Track3D({.target = "Lamp", .property = "light.range", .times = {0.0F, end}, .values = {1.0F, 2.0F}}));
    const Clip3D moved = raise(std::move(fade)).retargeted(BoneMap3D::byStandardNames(tallSkeleton()), shortMap(), {.framesPerSecond = 30.0F});
    EXPECT_EQ(moved.getDuration(), end);
    ASSERT_TRUE(moved.findTrack("ArmL", "rotation").has_value());
    EXPECT_EQ(moved.getTracks()[*moved.findTrack("ArmL", "rotation")].getKeyCount(), 1929U);
}

TEST_F(BoneMap3DTest, RefusesAClipThatMovesWhatTheMapsDoNotCover) {
    const BoneMap3D tallMap = BoneMap3D::byStandardNames(tallSkeleton());
    const BoneMap3D smallMap = shortMap();
    std::vector<Track3D> finger;
    finger.push_back(Track3D({.target = "leftIndexProximal", .property = "rotation", .type = Track3D::Type::Quat, .times = {0.0F}, .values = {0.0F, 0.0F, 0.0F, 1.0F}}));
    EXPECT_EQ(retargetError(raise(std::move(finger)), tallMap, smallMap), "The clip \"raise\" moves \"leftIndexProximal\" with the bone \"leftIndexProximal\", which the bone map of the other skeleton lacks. Map it there, or leave the bone out with \"ignoredBones\".");

    std::vector<Track3D> tail;
    tail.push_back(Track3D({.target = "tail", .property = "rotation", .type = Track3D::Type::Quat, .times = {0.0F}, .values = {0.0F, 0.0F, 0.0F, 1.0F}}));
    EXPECT_EQ(retargetError(raise(std::move(tail)), tallMap, smallMap), "The clip \"raise\" moves the bone \"tail\", which the bone map of its skeleton leaves out. Map it to a bone of the profile, or leave it out with \"ignoredBones\".");

    EXPECT_EQ(retargetError(raise(), tallMap, smallMap, {.ignoredBones = {"wing"}}), "The bone \"wing\" of \"ignoredBones\" is not a bone of the skeleton of the clip \"raise\".");
    EXPECT_EQ(retargetError(raise(), tallMap, smallMap, {.framesPerSecond = 0.0F}), "Retargeting the clip \"raise\" needs a number of frames per second above 0, not 0.");
}

} // namespace haylen::animation3d
