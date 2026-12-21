#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <numbers>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/2d/animation/Animator2D.hpp"
#include "haylen/animation/StateGraph.hpp"
#include "haylen/animation/StateGraphPlayer.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/StatePart.hpp"
#include "support/EngineFixture.hpp"
#include "support/SkeletonFiles.hpp"
#include "support/VectorExpectations.hpp"

namespace haylen::animation2d {

class Animator2DTest : public ::testing::Test {
  protected:
    [[nodiscard]] static std::shared_ptr<Pose2D> makePose(test::EngineFixture& fixture) {
        return std::make_shared<Pose2D>(test::SkeletonFiles::load(fixture.engine().getGraphics()));
    }

    [[nodiscard]] static std::size_t findBone(const Pose2D& pose, std::string_view name) {
        const std::optional<std::size_t> bone = pose.findBone(name);
        if (!bone) {
            throw std::runtime_error("The skeleton has no bone \"" + std::string(name) + "\".");
        }

        return *bone;
    }
};

TEST_F(Animator2DTest, PlaysClipsInLayersAndReportsTheirEvents) {
    test::EngineFixture fixture;
    const std::shared_ptr<Pose2D> pose = makePose(fixture);
    Animator2D animator(pose);
    std::vector<std::string> heard;
    animator.eventFired.connect([&heard](const animation::Event& event) { heard.push_back(event.name + ":" + event.data.at("foot").get<std::string>()); });

    // Halfway through the wave the arm turned back by 45 degrees, and the event fires once per pass.
    animator.play("wave", {});
    animator.update(0.5F);
    EXPECT_NEAR(pose->getBonePose(findBone(*pose, "upper")).rotation, std::numbers::pi_v<float> * 0.25F, 1.0e-4F);
    animator.update(0.75F);
    animator.update(2.0F);
    EXPECT_EQ(heard, (std::vector<std::string>{"step:left", "step:left", "step:left"}));

    // A second layer mixes on top, by its weight, and reports the end of a clip that plays once with the time it ended at.
    std::vector<std::string> completed;
    animator.completed.connect([&completed](const animation::Event& event) { completed.push_back(event.name + "@" + std::to_string(static_cast<int>(event.time))); });
    animator.play("lift", {.layer = 1, .loop = animation::Loop::Once});
    animator.setLayerWeight(1, 0.5F);
    animator.update(1.0F);
    test::VectorExpectations::expectNear(pose->getBonePose(findBone(*pose, "body")).position, {0.0F, -37.0F});
    EXPECT_EQ(animator.getLayerClip(1), "lift");
    EXPECT_EQ(completed, (std::vector<std::string>{"lift@1"}));
    EXPECT_TRUE(animator.isPlaying());

    animator.stop(0);
    animator.update(0.1F);
    EXPECT_FALSE(animator.isPlaying());
    EXPECT_THROW(animator.play("wave", {.layer = Animator2D::kMaxLayers}), std::out_of_range);
    EXPECT_THROW(animator.play("swim", {}), std::invalid_argument);
    EXPECT_THROW(Animator2D(nullptr), std::invalid_argument);
}

TEST_F(Animator2DTest, ReportsEventsSafelyWhenListenersUpdateAndLongStepsPass) {
    test::EngineFixture fixture;
    Animator2D animator(makePose(fixture));
    animator.play("wave", {});

    // A listener that updates the animator again hears its own events without losing the ones still waiting.
    std::vector<int> heard;
    bool nested = false;
    // clang-format off
    animator.eventFired.connect([&](const animation::Event& event) {
        heard.push_back(event.data.at("weight").get<int>());

        if (!nested) {
            nested = true;
            animator.update(2.0F);
        }
    });
    // clang-format on
    animator.update(1.5F);
    EXPECT_EQ(heard.size(), 4U);

    // A step of a billion seconds reports the events of its last passes and ends.
    heard.clear();
    animator.update(1.0e9F);
    EXPECT_GE(heard.size(), 1U);
    EXPECT_LE(heard.size(), 3U);
}

TEST_F(Animator2DTest, CrossfadesBetweenClips) {
    test::EngineFixture fixture;
    const std::shared_ptr<Pose2D> pose = makePose(fixture);
    Animator2D animator(pose);
    animator.play("wave", {.loop = animation::Loop::Once});
    animator.update(1.0F);
    const std::size_t upper = findBone(*pose, "upper");
    EXPECT_NEAR(pose->getBonePose(upper).rotation, 0.0F, 1.0e-4F);

    // The lift starts while the wave fades out over a second, so the arm returns to its rest halfway.
    animator.play("lift", {.loop = animation::Loop::Once, .fade = 1.0F});
    animator.update(0.5F);
    EXPECT_NEAR(pose->getBonePose(upper).rotation, std::numbers::pi_v<float> * 0.25F, 1.0e-3F);
    animator.update(0.6F);
    EXPECT_NEAR(pose->getBonePose(upper).rotation, std::numbers::pi_v<float> * 0.5F, 1.0e-3F);
}

// A simulation that rolls back takes the clips, the crossfades and the weights of the layers back to a step through the part of the animator, which poses the pose at it, and the steps after it reach the same state as the first time.
TEST_F(Animator2DTest, RollsBackItsLayersThroughAPartOfTheSnapshots) {
    test::EngineFixture fixture;
    const std::shared_ptr<Pose2D> pose = makePose(fixture);
    Animator2D animator(pose);
    core::StatePart<Animator2D> part(animator);
    animator.play("wave", {.loop = animation::Loop::Once});
    const std::size_t upper = findBone(*pose, "upper");

    std::vector<float> rotations;
    for (std::uint64_t step = 0; step < 8; ++step) {
        part.save(step);
        if (step == 3) {
            animator.play("lift", {.loop = animation::Loop::Once, .fade = 0.4F});
            animator.setLayerWeight(1, 0.5F);
        }

        animator.update(0.1F);
        rotations.push_back(pose->getBonePose(upper).rotation);
    }

    const std::uint64_t ahead = animator.computeStateHash();
    part.restore(2);
    EXPECT_EQ(animator.getLayerClip(0), "wave");
    EXPECT_EQ(pose->getBonePose(upper).rotation, rotations[1]);
    for (std::uint64_t step = 2; step < 8; ++step) {
        if (step == 3) {
            animator.play("lift", {.loop = animation::Loop::Once, .fade = 0.4F});
            animator.setLayerWeight(1, 0.5F);
        }

        animator.update(0.1F);
        EXPECT_EQ(pose->getBonePose(upper).rotation, rotations[step]) << "Step " << step << ".";
    }

    EXPECT_EQ(animator.computeStateHash(), ahead);
}

TEST_F(Animator2DTest, PlaysTheStatesOfAGraphOnALayer) {
    test::EngineFixture fixture;
    const auto animator = std::make_shared<Animator2D>(makePose(fixture));
    const auto graph = std::make_shared<animation::StateGraph>(animation::StateGraph::parse(core::Json::parse(R"({"parameters": {"lifting": false}, "initial": "wave", "states": {"wave": {"clip": "wave"}, "lift": {"clip": "lift"}}, "transitions": [{"from": "wave", "to": "lift", "when": "lifting", "fade": 0.25}]})")));
    animation::StateGraphPlayer player(graph, std::make_shared<Animator2D::StateGraphTarget>(animator, 1));
    EXPECT_EQ(animator->getLayerClip(1), "wave");
    player.setBoolean("lifting", true);
    player.update(0.0F);
    EXPECT_EQ(animator->getLayerClip(1), "lift");
    EXPECT_TRUE(animator->isPlaying());
}

} // namespace haylen::animation2d
