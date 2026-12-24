#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <memory>
#include <nlohmann/json.hpp>
#include <span>
#include <stdexcept>
#include <vector>

#include "haylen/2d/animation/BatchAnimator2D.hpp"
#include "haylen/2d/animation/SpriteAnimation2D.hpp"
#include "haylen/animation/Loop.hpp"
#include "haylen/animation/StateGraph.hpp"
#include "haylen/animation/StateGraphPlayer.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/JsonReader.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::animation2d {

class BatchAnimator2DTest : public ::testing::Test {
  protected:
    // Four frames of 16 by 16 in a row, each shown for a tenth of a second.
    [[nodiscard]] static SpriteAnimation2D makeStrip(animation::Loop loop) {
        SpriteAnimation2D animation{.loop = loop};
        for (int index = 0; index < 4; ++index) {
            animation.frames.push_back({.source = {static_cast<float>(index) * 16.0F, 0.0F, 16.0F, 16.0F}, .originalSize = {16.0F, 16.0F}, .duration = 0.1F});
        }

        return animation;
    }
};

TEST_F(BatchAnimator2DTest, AdvancesEveryMemberAtItsOwnSpeedAndReportsTheFramesThatChange) {
    BatchAnimator2D animator;
    animator.addAnimation("walk", makeStrip(animation::Loop::Loop));
    animator.addAnimation("attack", makeStrip(animation::Loop::Once));
    const std::size_t slow = animator.add("walk", 0.5F);
    const std::size_t fast = animator.add("walk", 2.0F);
    const std::size_t striking = animator.add("attack");

    std::vector<std::size_t> shown;
    animator.onFrame = [&shown](std::size_t member) { shown.push_back(member); };
    animator.update(0.11F);
    EXPECT_EQ(animator.getFrame(slow), 0U);
    EXPECT_EQ(animator.getFrame(fast), 2U);
    EXPECT_EQ(animator.getFrame(striking), 1U);
    EXPECT_EQ(shown, (std::vector<std::size_t>{fast, striking}));
    EXPECT_EQ(animator.getShownFrame(fast).source.x, 32.0F);

    // A one-shot animation ends once, in the update that reaches its end.
    std::vector<std::size_t> heard;
    animator.completed.connect([&heard](std::span<const std::size_t> ended) { heard.assign(ended.begin(), ended.end()); });
    animator.update(0.4F);
    EXPECT_EQ(heard, (std::vector<std::size_t>{striking}));
    EXPECT_EQ(std::vector<std::size_t>(animator.getFinished().begin(), animator.getFinished().end()), heard);
    heard.clear();
    animator.update(0.4F);
    EXPECT_TRUE(heard.empty());
    EXPECT_EQ(animator.getFrame(striking), 3U);

    shown.clear();
    animator.play(striking, "attack", true);
    EXPECT_EQ(animator.getFrame(striking), 0U);
    EXPECT_EQ(shown, (std::vector<std::size_t>{striking}));
    animator.remove(slow);
    EXPECT_EQ(animator.size(), 2U);
    EXPECT_EQ(animator.getAnimation(1), "attack");
}

TEST_F(BatchAnimator2DTest, ReplacesAnimationsAndHearsEndsWhileListenersUpdate) {
    BatchAnimator2D animator;
    animator.addAnimation("walk", makeStrip(animation::Loop::Loop));
    const std::size_t walker = animator.add("walk");
    animator.update(0.35F);
    ASSERT_EQ(animator.getFrame(walker), 3U);

    // A shorter animation in place of the one a member plays shows the frame of its time among the new frames.
    SpriteAnimation2D shorter{.loop = animation::Loop::Loop};
    shorter.frames.push_back({.source = {0.0F, 0.0F, 16.0F, 16.0F}, .originalSize = {16.0F, 16.0F}, .duration = 0.2F});
    shorter.frames.push_back({.source = {16.0F, 0.0F, 16.0F, 16.0F}, .originalSize = {16.0F, 16.0F}, .duration = 0.2F});
    std::vector<std::size_t> shown;
    animator.onFrame = [&shown](std::size_t member) { shown.push_back(member); };
    animator.addAnimation("walk", shorter);
    EXPECT_EQ(animator.getFrame(walker), 1U);
    EXPECT_EQ(shown, (std::vector<std::size_t>{walker}));

    // A listener that updates the animator again leaves the list the other listeners hear whole.
    animator.addAnimation("attack", makeStrip(animation::Loop::Once));
    const std::size_t first = animator.add("attack");
    const std::size_t second = animator.add("attack");
    std::vector<std::size_t> heard;
    animator.completed.connect([&animator](std::span<const std::size_t>) { animator.update(0.0F); });
    animator.completed.connect([&heard](std::span<const std::size_t> ended) { heard.assign(ended.begin(), ended.end()); });
    animator.update(0.5F);
    EXPECT_EQ(heard, (std::vector<std::size_t>{first, second}));
}

TEST_F(BatchAnimator2DTest, UpdatesLargeBatchesOnTheJobSystemLikeOnOneThread) {
    test::EngineFixture fixture;
    BatchAnimator2D serial;
    BatchAnimator2D parallel;

    for (BatchAnimator2D* animator : {&serial, &parallel}) {
        animator->addAnimation("walk", makeStrip(animation::Loop::PingPong));

        for (int index = 0; index < 10000; ++index) {
            static_cast<void>(animator->add("walk", 0.5F + static_cast<float>(index % 7) * 0.25F));
        }
    }

    for (int frame = 0; frame < 30; ++frame) {
        serial.update(1.0F / 60.0F);
        parallel.update(1.0F / 60.0F, &fixture.engine().getJobs());
    }

    for (std::size_t index = 0; index < serial.size(); index += 97) {
        EXPECT_EQ(serial.getFrame(index), parallel.getFrame(index));
        EXPECT_EQ(serial.getTime(index), parallel.getTime(index));
    }
}

TEST_F(BatchAnimator2DTest, AStateGraphStaysOnItsMemberAsOthersLeave) {
    // clang-format off
    const nlohmann::json document = nlohmann::json::parse(R"({
        "parameters": {"health": 1},
        "states": {"walk": {"clip": "walk"}, "fall": {"clip": "fall"}},
        "transitions": [{"from": "walk", "to": "fall", "when": "health <= 0"}, {"from": "fall", "to": "walk", "when": "health > 0"}]
    })");
    // clang-format on
    const auto graph = std::make_shared<const animation::StateGraph>(animation::StateGraph::parse(core::JsonReader(document, "enemy.animgraph")));
    const auto animator = std::make_shared<BatchAnimator2D>();
    animator->addAnimation("walk", makeStrip(animation::Loop::Loop));
    animator->addAnimation("fall", makeStrip(animation::Loop::Once));
    static_cast<void>(animator->add("walk"));
    static_cast<void>(animator->add("walk"));
    const std::size_t enemy = animator->add("walk", 3.0F);
    animation::StateGraphPlayer player(graph, std::make_shared<BatchAnimator2D::StateGraphTarget>(animator, enemy));

    animator->remove(0);
    static_cast<void>(animator->add("walk"));
    player.setNumber("health", 0.0F);
    player.update(0.1F);
    EXPECT_EQ(animator->getAnimation(0), "walk");
    EXPECT_EQ(animator->getAnimation(1), "fall");
    EXPECT_EQ(animator->getSpeed(1), 3.0F);
    EXPECT_EQ(animator->getAnimation(2), "walk");

    // The player whose member left says so, and nobody else takes its clips.
    animator->remove(std::array{0U, 1U});
    player.setNumber("health", 1.0F);
    EXPECT_THROW(player.update(0.1F), std::logic_error);
    EXPECT_EQ(animator->size(), 1U);
    EXPECT_EQ(animator->getAnimation(0), "walk");
}

TEST_F(BatchAnimator2DTest, RefusesAnimationsItCannotPlay) {
    BatchAnimator2D animator;
    animator.addAnimation("walk", makeStrip(animation::Loop::Loop));
    EXPECT_THROW(animator.addAnimation("", makeStrip(animation::Loop::Loop)), std::invalid_argument);
    SpriteAnimation2D ticked = makeStrip(animation::Loop::Loop);
    for (SpriteFrame2D& frame : ticked.frames) {
        frame.ticks = 2;
    }

    EXPECT_THROW(animator.addAnimation("ticked", ticked), std::invalid_argument);

    try {
        static_cast<void>(animator.add("run"));
        FAIL();
    } catch (const std::invalid_argument& error) {
        EXPECT_STREQ(error.what(), "The animation \"run\" does not exist in this animated batch.");
    }

    EXPECT_THROW(animator.step(1), std::logic_error);
    EXPECT_THROW(animator.play(4, "walk"), std::out_of_range);

    BatchAnimator2D steps;
    steps.addAnimation("ticked", ticked);
    static_cast<void>(steps.add("ticked"));
    steps.step(5);
    EXPECT_EQ(steps.getFrame(0), 2U);
    EXPECT_THROW(steps.update(0.1F), std::logic_error);
}

} // namespace haylen::animation2d
