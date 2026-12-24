#include <gtest/gtest.h>

#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/2d/animation/Pose2D.hpp"
#include "haylen/core/Engine.hpp"
#include "support/EngineFixture.hpp"
#include "support/SkeletonFiles.hpp"
#include "support/VectorExpectations.hpp"

namespace haylen::animation2d {

class Pose2DTest : public ::testing::Test {
  protected:
    [[nodiscard]] static Pose2D makePose(test::EngineFixture& fixture, const char* document = test::SkeletonFiles::kSkeleton) {
        return Pose2D(test::SkeletonFiles::load(fixture.engine().getGraphics(), document));
    }

    [[nodiscard]] static std::size_t findBone(const Pose2D& pose, std::string_view name) {
        const std::optional<std::size_t> bone = pose.findBone(name);
        if (!bone) {
            throw std::runtime_error("The skeleton has no bone \"" + std::string(name) + "\".");
        }

        return *bone;
    }
};

TEST_F(Pose2DTest, ComposesBoneTransformsFromTheRestPose) {
    test::EngineFixture fixture;
    Pose2D pose = makePose(fixture);
    pose.position = {200.0F, 300.0F};
    pose.computeWorldTransforms();

    // The upper arm turns a quarter down from the body, so the forearm starts 30 below the shoulder.
    const std::size_t lower = findBone(pose, "lower");
    test::VectorExpectations::expectNear(pose.getBoneWorld(findBone(pose, "upper")).getTranslation(), {210.0F, 248.0F});
    test::VectorExpectations::expectNear(pose.getBoneWorld(lower).getTranslation(), {210.0F, 278.0F});
    const std::optional<math::Vec2> tip = pose.getPoint("tip");
    ASSERT_TRUE(tip.has_value());
    test::VectorExpectations::expectNear(*tip, {210.0F, 308.0F});

    // A bone moved by hand returns to its rest pose.
    pose.getBonePose(lower).rotation = 1.0F;
    pose.setRest();
    EXPECT_FLOAT_EQ(pose.getBonePose(lower).rotation, 0.0F);
    EXPECT_THROW(Pose2D(nullptr), std::invalid_argument);
}

TEST_F(Pose2DTest, ReachesTargetsWithTwoBones) {
    test::EngineFixture fixture;
    Pose2D pose = makePose(fixture);
    pose.setIkMix("reach", 1.0F);
    pose.setIkTarget("reach", {40.0F, -52.0F});
    pose.setRest();
    pose.computeWorldTransforms();

    // The shoulder sits at (10, -52) and the arm is 60 long, so a target 30 away bends the elbow while the end of the forearm lands on it.
    const std::size_t lower = findBone(pose, "lower");
    test::VectorExpectations::expectNear(pose.getBoneWorld(lower).apply({30.0F, 0.0F}), {40.0F, -52.0F});
    const float bentUp = pose.getBoneWorld(lower).getTranslation().y;

    Pose2D other = makePose(fixture, R"({"atlas": "a", "bones": [{"name": "root"}, {"name": "body", "parent": "root", "y": -32}, {"name": "upper", "parent": "body", "x": 10, "y": -20, "rotation": 90, "length": 30}, {"name": "lower", "parent": "upper", "x": 30, "length": 30}, {"name": "aim", "parent": "root"}], "ik": [{"name": "reach", "bones": ["upper", "lower"], "target": "aim", "bendPositive": false}]})");
    other.setIkTarget("reach", {40.0F, -52.0F});
    other.computeWorldTransforms();
    test::VectorExpectations::expectNear(other.getBoneWorld(findBone(other, "lower")).apply({30.0F, 0.0F}), {40.0F, -52.0F});
    EXPECT_NEAR(other.getBoneWorld(findBone(other, "lower")).getTranslation().y, -52.0F - (bentUp + 52.0F), 1.0e-3F);

    // A target out of reach stretches the arm straight toward it.
    pose.setIkTarget("reach", {200.0F, -52.0F});
    pose.setRest();
    pose.computeWorldTransforms();
    test::VectorExpectations::expectNear(pose.getBoneWorld(lower).apply({30.0F, 0.0F}), {70.0F, -52.0F});
}

// A character that faces the other way through a negative scale bends its joints to the mirrored side.
TEST_F(Pose2DTest, MirrorsTheJointsOfACharacterThatTurnsAround) {
    test::EngineFixture fixture;
    Pose2D pose = makePose(fixture);
    pose.setIkMix("reach", 1.0F);
    pose.setIkTarget("reach", {40.0F, -40.0F});
    pose.setRest();
    pose.computeWorldTransforms();
    const std::size_t lower = findBone(pose, "lower");
    const math::Vec2 elbow = pose.getBoneWorld(lower).getTranslation();

    pose.scale = {-1.0F, 1.0F};
    pose.setIkTarget("reach", {-40.0F, -40.0F});
    pose.setRest();
    pose.computeWorldTransforms();
    test::VectorExpectations::expectNear(pose.getBoneWorld(lower).getTranslation(), {-elbow.x, elbow.y});
    test::VectorExpectations::expectNear(pose.getBoneWorld(lower).apply({30.0F, 0.0F}), {-40.0F, -40.0F});
}

// A mesh that one of two clips bends goes back to its rest over the crossfade, not at its first frame.
TEST_F(Pose2DTest, FadesTheDeformOfAClipIntoOneWithoutIt) {
    test::EngineFixture fixture;
    Pose2D pose = makePose(fixture);
    const Skeleton2D& skeleton = pose.getSkeleton();
    Pose2D::Snapshot base;
    Pose2D::Snapshot from;
    pose.save(base);
    skeleton.findClip("flap")->sample(pose, 1.0F, 1.0F);
    pose.save(from);
    pose.restore(base);
    skeleton.findClip("lift")->sample(pose, 1.0F, 1.0F);
    pose.blend(base, from, 0.25F, 1.0F);

    const std::vector<float>& offsets = pose.getSlotPose(1).deform;
    ASSERT_EQ(offsets.size(), 8U);
    EXPECT_NEAR(offsets[2], 3.0F, 1.0e-5F);
}

// A bone whose parent is scaled to nothing has no place inside the parent for the target of a transform constraint, so it keeps its position and the pose goes on.
TEST_F(Pose2DTest, KeepsTheBonesOfAParentScaledToNothingWhereTheyAre) {
    test::EngineFixture fixture;
    Pose2D pose = makePose(fixture, R"({"atlas": "a", "bones": [{"name": "root"}, {"name": "hidden", "parent": "root", "scaleX": 0, "scaleY": 0}, {"name": "follower", "parent": "hidden", "x": 5}, {"name": "aim", "parent": "root", "x": 40, "y": 10}], "transform": [{"name": "stick", "target": "aim", "bones": ["follower"], "rotateMix": 0, "translateMix": 1}]})");
    pose.computeWorldTransforms();
    test::VectorExpectations::expectNear(pose.getBoneWorld(findBone(pose, "follower")).getTranslation(), {0.0F, 0.0F});
}

TEST_F(Pose2DTest, SwapsSkinsAndAttachments) {
    test::EngineFixture fixture;
    Pose2D pose = makePose(fixture);
    pose.setSkin("sword");
    pose.setAttachment("hand", "fist");
    EXPECT_EQ(pose.getSkin(), "sword");
    const std::optional<std::size_t> hand = pose.getSkeleton().findSlot("hand");
    ASSERT_TRUE(hand.has_value());
    ASSERT_NE(pose.getSlotPose(*hand).attachment, nullptr);
    EXPECT_EQ(pose.getSlotPose(*hand).attachment->frame, "blade");
    EXPECT_THROW(pose.setAttachment("hand", "shield"), std::invalid_argument);

    // Every update of an animator starts from the rest, which keeps what the app put in a slot until it sets a skin.
    pose.setAttachment("hand", "");
    pose.setRest();
    EXPECT_EQ(pose.getSlotPose(*hand).attachment, nullptr);
    pose.setSkin("sword");
    pose.setRest();
    EXPECT_NE(pose.getSlotPose(*hand).attachment, nullptr);
    EXPECT_THROW(pose.setSkin("armor"), std::invalid_argument);
}

} // namespace haylen::animation2d
