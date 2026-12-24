#include <gtest/gtest.h>

#include <limits>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/2d/animation/ClipPlayer2D.hpp"
#include "haylen/2d/animation/Pose2D.hpp"
#include "haylen/core/Engine.hpp"
#include "support/EngineFixture.hpp"
#include "support/SkeletonFiles.hpp"

namespace haylen::animation2d {

class ClipPlayer2DTest : public ::testing::Test {};

TEST_F(ClipPlayer2DTest, PlaysBackAndForthAndReportsTheEndOfAClipThatPlaysOnce) {
    test::EngineFixture fixture;
    const std::shared_ptr<Skeleton2D> skeleton = test::SkeletonFiles::load(fixture.engine().getGraphics());
    ClipPlayer2D player(skeleton, "wave", {.loop = animation::Loop::PingPong});
    std::vector<std::string> heard;
    player.eventFired.connect([&heard, &player](const animation::Event& event) { heard.push_back(event.name + "@" + std::to_string(player.getTime())); });

    // A ping-pong pass turns at the end and passes the event once each way.
    player.update(0.75F);
    player.update(0.5F);
    EXPECT_NEAR(player.getTime(), 0.75F, 1.0e-5F);
    player.update(0.5F);
    EXPECT_EQ(heard.size(), 2U);
    EXPECT_NEAR(player.getElapsed(), 1.75F, 1.0e-5F);

    // A clip that plays once stops at its end and reports it with the time it ended at.
    std::vector<float> ends;
    player.completed.connect([&ends](const animation::Event& event) { ends.push_back(event.time); });
    player.setLoop(animation::Loop::Once);
    player.setTime(0.0F);
    player.update(5.0F);
    EXPECT_TRUE(player.isFinished());
    EXPECT_FALSE(player.isMoving());
    EXPECT_EQ(ends, (std::vector<float>{1.0F}));

    // A clip set to its end reaches it with the next update, and one that loops from then on moves again.
    player.setTime(1.0F);
    player.update(0.1F);
    EXPECT_TRUE(player.isFinished());
    EXPECT_EQ(ends.size(), 2U);
    player.setLoop(animation::Loop::Loop);
    EXPECT_FALSE(player.isFinished());
    EXPECT_TRUE(player.isMoving());

    // A player samples its clip into a pose at its time.
    Pose2D pose(skeleton);
    player.sample(pose, 1.0F);
    pose.computeWorldTransforms();
    const std::optional<std::size_t> upper = pose.findBone("upper");
    ASSERT_TRUE(upper.has_value());
    EXPECT_NEAR(pose.getBonePose(*upper).rotation, 0.0F, 1.0e-4F);

    EXPECT_THROW(player.setTime(2.0F), std::invalid_argument);
    EXPECT_THROW(player.setClip("swim"), std::invalid_argument);
    EXPECT_THROW(ClipPlayer2D(skeleton, "wave", {.speed = std::numeric_limits<float>::infinity()}), std::invalid_argument);
}

TEST_F(ClipPlayer2DTest, RefusesAnUpdateFromItsOwnListener) {
    test::EngineFixture fixture;
    ClipPlayer2D player(test::SkeletonFiles::load(fixture.engine().getGraphics()), "wave", {});
    player.eventFired.connect([&player](const animation::Event&) { player.update(0.1F); });
    EXPECT_THROW(player.update(0.6F), std::logic_error);

    // The player stays usable after the refusal.
    player.update(0.1F);
    EXPECT_NEAR(player.getTime(), 0.7F, 1.0e-5F);
}

} // namespace haylen::animation2d
