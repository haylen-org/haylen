#include <gtest/gtest.h>

#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/ai/BehaviorTree.hpp"
#include "haylen/ai/Blackboard.hpp"
#include "haylen/ai/InfluenceMap.hpp"
#include "haylen/ai/ResponseCurve.hpp"
#include "haylen/ai/UtilitySelector.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Random.hpp"

namespace haylen::ai {

class BehaviorTreeTest : public ::testing::Test {
  protected:
    // An action that runs for the given number of ticks, then returns the result, and records its calls.
    BehaviorTree::Node step(std::string name, int ticks, BehaviorStatus result) {
        auto remaining = std::make_shared<int>(ticks);
        // clang-format off
        return BehaviorTree::action([this, name = std::move(name), remaining, ticks, result](Blackboard&, float) {
            calls.push_back(name);

            if (--*remaining > 0) {
                return BehaviorStatus::Running;
            }

            *remaining = ticks;
            return result;
        });
        // clang-format on
    }

    std::vector<std::string> calls;
};

TEST_F(BehaviorTreeTest, SequencesAndSelectorsResumeTheirRunningChild) {
    BehaviorTree tree(BehaviorTree::sequence({step("aim", 1, BehaviorStatus::Success), step("shoot", 2, BehaviorStatus::Success), step("reload", 1, BehaviorStatus::Failure)}));
    EXPECT_EQ(tree.getNodeCount(), 4U);
    EXPECT_EQ(tree.tick(0.1F), BehaviorStatus::Running);
    EXPECT_EQ(calls, (std::vector<std::string>{"aim", "shoot"}));
    EXPECT_EQ(tree.tick(0.1F), BehaviorStatus::Failure);
    EXPECT_EQ(calls, (std::vector<std::string>{"aim", "shoot", "shoot", "reload"}));
    EXPECT_EQ(tree.getStatus(), BehaviorStatus::Failure);

    calls.clear();
    BehaviorTree fallback(BehaviorTree::selector({step("flee", 1, BehaviorStatus::Failure), step("hide", 2, BehaviorStatus::Success), step("fight", 1, BehaviorStatus::Success)}));
    EXPECT_EQ(fallback.tick(0.1F), BehaviorStatus::Running);
    EXPECT_EQ(fallback.tick(0.1F), BehaviorStatus::Success);
    EXPECT_EQ(calls, (std::vector<std::string>{"flee", "hide", "hide"}));
    EXPECT_EQ(BehaviorTree(BehaviorTree::selector({})).tick(0.1F), BehaviorStatus::Failure);
    EXPECT_EQ(BehaviorTree(BehaviorTree::sequence({})).tick(0.1F), BehaviorStatus::Success);
}

TEST_F(BehaviorTreeTest, DecoratorsReshapeResults) {
    EXPECT_EQ(BehaviorTree(BehaviorTree::inverter(step("a", 1, BehaviorStatus::Success))).tick(0.0F), BehaviorStatus::Failure);
    EXPECT_EQ(BehaviorTree(BehaviorTree::inverter(step("a", 2, BehaviorStatus::Success))).tick(0.0F), BehaviorStatus::Running);
    EXPECT_EQ(BehaviorTree(BehaviorTree::succeeder(step("a", 1, BehaviorStatus::Failure))).tick(0.0F), BehaviorStatus::Success);
    EXPECT_EQ(BehaviorTree(BehaviorTree::failer(step("a", 1, BehaviorStatus::Success))).tick(0.0F), BehaviorStatus::Failure);

    BehaviorTree three(BehaviorTree::repeater(step("patrol", 1, BehaviorStatus::Success), 3));
    EXPECT_EQ(three.tick(0.1F), BehaviorStatus::Running);
    EXPECT_EQ(three.tick(0.1F), BehaviorStatus::Running);
    EXPECT_EQ(three.tick(0.1F), BehaviorStatus::Success);

    int attempts = 0;
    BehaviorTree retry(BehaviorTree::retry(BehaviorTree::condition([&attempts](Blackboard&) { return ++attempts == 3; }), 5));
    EXPECT_EQ(retry.tick(0.1F), BehaviorStatus::Running);
    EXPECT_EQ(retry.tick(0.1F), BehaviorStatus::Running);
    EXPECT_EQ(retry.tick(0.1F), BehaviorStatus::Success);
    BehaviorTree giveUp(BehaviorTree::retry(BehaviorTree::condition([](Blackboard&) { return false; }), 2));
    EXPECT_EQ(giveUp.tick(0.1F), BehaviorStatus::Running);
    EXPECT_EQ(giveUp.tick(0.1F), BehaviorStatus::Failure);

    // A repeater waits while its child runs, and only a finished child counts.
    BehaviorTree once(BehaviorTree::repeater(step("walk", 2, BehaviorStatus::Success), 1));
    EXPECT_EQ(once.tick(0.1F), BehaviorStatus::Running);
    EXPECT_EQ(once.tick(0.1F), BehaviorStatus::Success);
}

TEST_F(BehaviorTreeTest, TimersFollowTheTreeClock) {
    BehaviorTree wait(BehaviorTree::wait(1.0F));
    EXPECT_EQ(wait.tick(0.5F), BehaviorStatus::Running);
    EXPECT_EQ(wait.tick(0.5F), BehaviorStatus::Success);
    EXPECT_DOUBLE_EQ(wait.getTime(), 1.0);

    BehaviorTree cooldown(BehaviorTree::cooldown(step("bark", 1, BehaviorStatus::Success), 1.0F));
    EXPECT_EQ(cooldown.tick(0.25F), BehaviorStatus::Success);
    EXPECT_EQ(cooldown.tick(0.25F), BehaviorStatus::Failure);
    EXPECT_EQ(cooldown.tick(0.5F), BehaviorStatus::Failure);
    EXPECT_EQ(cooldown.tick(0.25F), BehaviorStatus::Success);
    EXPECT_EQ(calls.size(), 2U);

    BehaviorTree timeout(BehaviorTree::timeout(step("chase", 10, BehaviorStatus::Success), 0.3F));
    EXPECT_EQ(timeout.tick(0.2F), BehaviorStatus::Running);
    EXPECT_EQ(timeout.tick(0.2F), BehaviorStatus::Failure);
    EXPECT_EQ(timeout.tick(0.2F), BehaviorStatus::Running);

    cooldown.reset();
    EXPECT_EQ(cooldown.tick(0.1F), BehaviorStatus::Success);
}

// After twelve days of ticks a float no longer grows by the step of a frame, so a cooldown would never end.
TEST_F(BehaviorTreeTest, CooldownsEndAfterDaysOfTicks) {
    BehaviorTree cooldown(BehaviorTree::cooldown(step("bark", 1, BehaviorStatus::Success), 1.0F));
    EXPECT_EQ(cooldown.tick(1000000.0F), BehaviorStatus::Success);

    int frames = 0;
    while (cooldown.tick(1.0F / 60.0F) == BehaviorStatus::Failure && frames < 120) {
        ++frames;
    }

    EXPECT_EQ(frames, 59);
    EXPECT_GT(cooldown.getTime(), 1000001.0);
}

TEST_F(BehaviorTreeTest, ParallelNodesCountSuccessesAndFailures) {
    BehaviorTree both(BehaviorTree::parallel({step("walk", 2, BehaviorStatus::Success), step("talk", 3, BehaviorStatus::Success)}, 2));
    EXPECT_EQ(both.tick(0.1F), BehaviorStatus::Running);
    EXPECT_EQ(both.tick(0.1F), BehaviorStatus::Running);
    EXPECT_EQ(both.tick(0.1F), BehaviorStatus::Success);
    // The walk finished on the second tick, so only the talk ran on the third.
    EXPECT_EQ(calls, (std::vector<std::string>{"walk", "talk", "walk", "talk", "talk"}));

    BehaviorTree either(BehaviorTree::parallel({step("a", 1, BehaviorStatus::Failure), step("b", 1, BehaviorStatus::Failure)}, 1));
    EXPECT_EQ(either.tick(0.1F), BehaviorStatus::Failure);
    BehaviorTree first(BehaviorTree::parallel({step("a", 1, BehaviorStatus::Success), step("b", 5, BehaviorStatus::Failure)}, 1));
    EXPECT_EQ(first.tick(0.1F), BehaviorStatus::Success);
}

TEST_F(BehaviorTreeTest, LeavesShareTheBlackboard) {
    // clang-format off
    BehaviorTree tree(BehaviorTree::sequence({
        BehaviorTree::condition([](Blackboard& board) { return board.has("target"); }),
        BehaviorTree::action([](Blackboard& board, float dt) {
            core::Variant* distance = board.find("distance");
            if (distance == nullptr) {
                ADD_FAILURE() << "The blackboard has no distance.";
                return BehaviorStatus::Failure;
            }

            *distance = core::Variant::fromNumber(distance->getNumber() - 10.0 * dt);
            return distance->getNumber() <= 0.0 ? BehaviorStatus::Success : BehaviorStatus::Running;
        }),
    }));
    // clang-format on
    EXPECT_EQ(tree.tick(1.0F), BehaviorStatus::Failure);
    tree.getBlackboard().set("target", core::Variant::fromString("player"));
    tree.getBlackboard().set("distance", core::Variant::fromNumber(15.0));
    EXPECT_EQ(tree.tick(1.0F), BehaviorStatus::Running);
    EXPECT_EQ(tree.tick(1.0F), BehaviorStatus::Success);

    Blackboard& board = tree.getBlackboard();
    const core::Variant* target = board.find("target");
    ASSERT_NE(target, nullptr);
    EXPECT_EQ(target->getString(), "player");
    EXPECT_EQ(board.find("missing"), nullptr);
    EXPECT_EQ(board.getValues().begin()->first, "distance");
    EXPECT_EQ(board.size(), 2U);
    board.erase("target");
    EXPECT_FALSE(board.has("target"));
    board.clear();
    EXPECT_EQ(board.size(), 0U);
}

TEST_F(BehaviorTreeTest, RejectsMalformedTrees) {
    BehaviorTree::Node bare = BehaviorTree::inverter(BehaviorTree::wait(1.0F));
    bare.children.clear();
    EXPECT_THROW(BehaviorTree{bare}, std::invalid_argument);
    EXPECT_THROW(BehaviorTree(BehaviorTree::action(nullptr)), std::invalid_argument);
    EXPECT_THROW(BehaviorTree(BehaviorTree::parallel({BehaviorTree::wait(1.0F)}, 2)), std::invalid_argument);
    EXPECT_THROW(BehaviorTree(BehaviorTree::repeater(BehaviorTree::wait(1.0F), -1)), std::invalid_argument);
    EXPECT_THROW(BehaviorTree(BehaviorTree::retry(BehaviorTree::wait(1.0F), -2)), std::invalid_argument);
    EXPECT_EQ(core::EnumNames<BehaviorStatus>::fromName("running"), BehaviorStatus::Running);
    EXPECT_EQ(core::EnumNames<BehaviorStatus>::name(BehaviorStatus::Failure), "failure");
}

TEST(UtilitySelectorTest, PicksTheOptionWithTheBestScore) {
    float health = 100.0F;
    float distance = 50.0F;
    UtilitySelector selector;
    const std::size_t attack = selector.add({.name = "attack", .considerations = {{.name = "health", .input = [&health] { return health; }, .maximum = 100.0F}, {.name = "near", .input = [&distance] { return distance; }, .maximum = 200.0F, .curve = {.slope = -1.0F, .offset = 1.0F}}}});
    const std::size_t flee = selector.add({.name = "flee", .considerations = {{.name = "danger", .input = [&health] { return health; }, .maximum = 100.0F, .curve = {.shape = ResponseCurve::Shape::Polynomial, .slope = -1.0F, .exponent = 2.0F, .offset = 1.0F}}}, .weight = 0.9F});

    const std::optional<UtilitySelector::Choice> healthy = selector.choose();
    ASSERT_TRUE(healthy.has_value());
    EXPECT_EQ(healthy->index, attack);
    health = 20.0F;
    const std::optional<UtilitySelector::Choice> hurt = selector.choose();
    ASSERT_TRUE(hurt.has_value());
    EXPECT_EQ(hurt->index, flee);
    EXPECT_NEAR(selector.score(flee), 0.9F * 0.96F, 1e-4F);

    // With a tolerance of zero every option with a score can come up.
    math::Random random(2);
    std::vector<int> picks(2);
    for (int pick = 0; pick < 200; ++pick) {
        const std::optional<UtilitySelector::Choice> choice = selector.choose(random, 0.0F);
        ASSERT_TRUE(choice.has_value());
        ++picks[choice->index];
    }

    EXPECT_GT(picks[attack], 0);
    EXPECT_GT(picks[flee], picks[attack]);
    const std::optional<UtilitySelector::Choice> best = selector.choose(random, 1.0F);
    ASSERT_TRUE(best.has_value());
    EXPECT_EQ(best->index, flee);

    health = 100.0F;
    distance = 200.0F;
    EXPECT_FALSE(selector.choose().has_value());
    EXPECT_FALSE(selector.choose(random, 0.5F).has_value());
    EXPECT_THROW(selector.add({.considerations = {{.input = [] { return 0.0F; }, .maximum = 0.0F}}}), std::invalid_argument);
}

TEST(ResponseCurveTest, ShapesStayWithinZeroAndOne) {
    for (const auto shape : {ResponseCurve::Shape::Linear, ResponseCurve::Shape::Polynomial, ResponseCurve::Shape::Logistic, ResponseCurve::Shape::Logit, ResponseCurve::Shape::Normal}) {
        const ResponseCurve curve{.shape = shape, .slope = 3.0F, .exponent = 2.0F, .shift = 0.5F};
        for (int step = -2; step <= 12; ++step) {
            const float value = curve.evaluate(static_cast<float>(step) / 10.0F);
            EXPECT_GE(value, 0.0F);
            EXPECT_LE(value, 1.0F);
        }
    }

    EXPECT_NEAR((ResponseCurve{.shape = ResponseCurve::Shape::Logistic, .slope = 10.0F, .shift = 0.5F}).evaluate(0.5F), 0.5F, 1e-5F);
    EXPECT_NEAR((ResponseCurve{.shape = ResponseCurve::Shape::Logit, .slope = 1.0F}).evaluate(0.5F), 0.5F, 1e-5F);
    EXPECT_NEAR((ResponseCurve{.shape = ResponseCurve::Shape::Normal, .slope = 1.0F, .exponent = 10.0F, .shift = 0.5F}).evaluate(0.5F), 1.0F, 1e-5F);
    EXPECT_EQ(core::EnumNames<ResponseCurve::Shape>::fromName("logit"), ResponseCurve::Shape::Logit);
    EXPECT_EQ(core::EnumNames<ResponseCurve::Shape>::name(ResponseCurve::Shape::Normal), "normal");
}

TEST(InfluenceMapTest, StampsSpreadsAndFindsExtremes) {
    InfluenceMap threat(20, 10, 10.0F, {100.0F, 0.0F});
    threat.stamp({155.0F, 55.0F}, 1.0F, 30.0F);
    EXPECT_FLOAT_EQ(threat.get(5, 5), 1.0F);
    EXPECT_FLOAT_EQ(threat.get(0, 0), 0.0F);
    EXPECT_NEAR(threat.sample({155.0F, 55.0F}), 1.0F, 1e-5F);
    EXPECT_EQ(threat.sample({50.0F, 50.0F}), 0.0F);

    // A stamp fades from its center to its radius by its falloff, a third of the way out here.
    InfluenceMap flat(20, 10, 10.0F, {100.0F, 0.0F});
    flat.stamp({155.0F, 55.0F}, 1.0F, 30.0F, Falloff::Constant);
    InfluenceMap steep(20, 10, 10.0F, {100.0F, 0.0F});
    steep.stamp({155.0F, 55.0F}, 1.0F, 30.0F, Falloff::Quadratic);
    EXPECT_FLOAT_EQ(flat.get(6, 5), 1.0F);
    EXPECT_NEAR(threat.get(6, 5), 2.0F / 3.0F, 1e-5F);
    EXPECT_NEAR(steep.get(6, 5), 4.0F / 9.0F, 1e-5F);

    // Spreading carries the influence to cells the stamp never reached, fading with distance.
    threat.propagate(0.5F, 0.5F);
    threat.propagate(0.5F, 0.5F);
    EXPECT_GT(threat.get(5, 9), 0.0F);
    EXPECT_GT(threat.get(9, 5), 0.0F);
    EXPECT_GT(threat.get(6, 5), threat.get(9, 5));

    const std::optional<InfluenceMap::Spot> hot = threat.findHighest({150.0F, 50.0F}, 100.0F);
    ASSERT_TRUE(hot.has_value());
    EXPECT_LT(math::Vec2::distance(hot->position, {155.0F, 55.0F}), 15.0F);
    const std::optional<InfluenceMap::Spot> cold = threat.findLowest({285.0F, 5.0F}, 1.0F);
    ASSERT_TRUE(cold.has_value());
    EXPECT_FLOAT_EQ(cold->value, threat.get(18, 0));
    EXPECT_FALSE(threat.findLowest({-500.0F, 0.0F}, 10.0F).has_value());

    InfluenceMap allies(20, 10, 10.0F, {100.0F, 0.0F});
    allies.fill(2.0F);
    allies.add(threat, -1.0F);
    EXPECT_FLOAT_EQ(allies.get(0, 0), 2.0F - threat.get(0, 0));
    allies.scale(0.5F);
    EXPECT_FLOAT_EQ(allies.get(0, 0), (2.0F - threat.get(0, 0)) * 0.5F);
    EXPECT_THROW(allies.add(InfluenceMap(2, 2, 1.0F)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(allies.get(20, 0)), std::out_of_range);
    EXPECT_THROW(InfluenceMap(0, 1, 1.0F), std::invalid_argument);
    EXPECT_EQ(core::EnumNames<Falloff>::fromName("quadratic"), Falloff::Quadratic);
    EXPECT_EQ(core::EnumNames<Falloff>::name(Falloff::Constant), "constant");
}

// A stamp without a radius reaches no cell, not even the one whose center it sits on.
TEST(InfluenceMapTest, StampsWithoutARadiusChangeNothing) {
    InfluenceMap map(2, 2, 10.0F);
    map.stamp(map.getCellCenter(0, 0), 5.0F, 0.0F);
    map.stamp(map.getCellCenter(1, 1), 5.0F, -1.0F, Falloff::Constant);
    EXPECT_EQ(map.get(0, 0), 0.0F);
    EXPECT_EQ(map.get(1, 1), 0.0F);
}

// An input runs while the selector walks its options, so an option that it adds would move them under the walk. The selector refuses it and takes the option once the choice is made.
TEST(UtilitySelectorTest, RefusesOptionsWhileItScores) {
    UtilitySelector selector;
    // clang-format off
    static_cast<void>(selector.add({.name = "attack", .considerations = {{.name = "range", .input = [&selector] {
        EXPECT_THROW(static_cast<void>(selector.add({.name = "flee"})), std::invalid_argument);
        EXPECT_THROW(static_cast<void>(selector.addConsideration(0, {.input = [] { return 1.0F; }})), std::invalid_argument);
        return 0.5F;
    }}}}));
    // clang-format on
    ASSERT_TRUE(selector.choose().has_value());
    EXPECT_EQ(selector.size(), 1U);
    EXPECT_EQ(selector.add({.name = "flee"}), 1U);
}

} // namespace haylen::ai
