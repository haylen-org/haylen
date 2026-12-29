#include <gtest/gtest.h>

#include <cstddef>
#include <format>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/animation/BlendTree.hpp"
#include "haylen/animation/Playhead.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"

namespace haylen::animation {

class BlendTreeTest : public ::testing::Test {
  protected:
    // The parameters of the trees of the tests by their slots: the number "speed", the vector "move" and the trigger "wave".
    static constexpr std::size_t kSpeed = 0;
    static constexpr std::size_t kMove = 1;
    static constexpr std::size_t kWave = 3;

    // The tolerance of weights that come from times summed over several updates.
    static constexpr float kTolerance = 1.0e-5F;

    // Reads the tree in `root` of a description, with the named trees of its `trees`.
    [[nodiscard]] static BlendTree parse(std::string_view description) {
        const core::Json document = core::Json::parse(description);
        const core::JsonReader reader(document, "tree.json");
        // clang-format off
        const auto slot = [](const core::JsonReader& name, BlendTree::Use use) -> std::size_t {
            const std::string text = name.readText();
            if (text == "speed" && use == BlendTree::Use::Number) {
                return kSpeed;
            }
            if (text == "move" && use == BlendTree::Use::Vector) {
                return kMove;
            }
            if (text == "wave" && use == BlendTree::Use::Trigger) {
                return kWave;
            }

            name.fail("a parameter of the test");
        };
        // clang-format on
        return BlendTree::parse(reader.at("root"), reader.find("trees"), slot);
    }

    [[nodiscard]] static std::string error(std::string_view description) {
        try {
            static_cast<void>(parse(description));
        } catch (const std::invalid_argument& failure) {
            return failure.what();
        }

        return {};
    }

    // Evaluates a tree for the values into the leaves, with clips of one second each, and answers its triggers as a player does.
    void evaluate(const BlendTree& tree, BlendTree::Playback& playback, float deltaSeconds) {
        leaves.clear();
        // clang-format off
        const auto duration = [](std::string_view) {
            return 1.0F;
        };
        // clang-format on
        std::vector<BlendTree::Answer> answers;
        tree.evaluate(values, playback, deltaSeconds, 1.0F, duration, leaves, answers);
        for (const BlendTree::Answer& answer : answers) {
            values[answer.slot] = answer.value;
        }
    }

    // The weight of a clip among the leaves, the sum of every leaf of it.
    [[nodiscard]] float getWeight(std::string_view clip) const {
        float sum = 0.0F;
        for (const BlendTree::Leaf& leaf : leaves) {
            sum += leaf.clip == clip ? leaf.weight : 0.0F;
        }

        return sum;
    }

    std::vector<float> values = std::vector<float>(4, 0.0F);
    std::vector<BlendTree::Leaf> leaves;
};

TEST_F(BlendTreeTest, SplitsTheWeightOfABlendOfTwoAndOfThreeByTheirValue) {
    const BlendTree pair = parse(R"({"root": {"node": "blend2", "inputs": ["idle", "walk"], "by": "speed"}})");
    BlendTree::Playback playback = pair.makePlayback();
    values[kSpeed] = 0.25F;
    evaluate(pair, playback, 0.1F);
    EXPECT_FLOAT_EQ(getWeight("idle"), 0.75F);
    EXPECT_FLOAT_EQ(getWeight("walk"), 0.25F);

    // A lean of three inputs goes to the first input below zero and to the last above it, and an input of no share leaves no leaf.
    const BlendTree lean = parse(R"({"root": {"node": "blend3", "inputs": ["left", "ahead", "right"], "by": "speed"}})");
    playback = lean.makePlayback();
    values[kSpeed] = -0.5F;
    evaluate(lean, playback, 0.1F);
    EXPECT_EQ(leaves.size(), 2U);
    EXPECT_FLOAT_EQ(getWeight("left"), 0.5F);
    EXPECT_FLOAT_EQ(getWeight("ahead"), 0.5F);
}

TEST_F(BlendTreeTest, BlendsTheNeighborsOfABlendSpaceOfOneDimension) {
    const BlendTree space = parse(R"({"root": {"node": "blendSpace", "by": "speed", "points": [{"input": "walk", "at": 1}, {"input": "run", "at": 3}, {"input": "idle", "at": 0}]}})");
    BlendTree::Playback playback = space.makePlayback();
    values[kSpeed] = 2.0F;
    evaluate(space, playback, 0.1F);
    EXPECT_FLOAT_EQ(getWeight("walk"), 0.5F);
    EXPECT_FLOAT_EQ(getWeight("run"), 0.5F);

    // Past an end, the point at that end takes the whole weight.
    values[kSpeed] = 5.0F;
    evaluate(space, playback, 0.1F);
    EXPECT_FLOAT_EQ(getWeight("run"), 1.0F);
    values[kSpeed] = -1.0F;
    evaluate(space, playback, 0.1F);
    EXPECT_FLOAT_EQ(getWeight("idle"), 1.0F);
}

TEST_F(BlendTreeTest, WeighsTheCornersOfTheTriangleOfABlendSpaceOfTwoDimensions) {
    const BlendTree space = parse(R"({"root": {"node": "blendSpace", "by": "move", "points": [{"input": "idle", "at": [0, 0]}, {"input": "right", "at": [1, 0]}, {"input": "ahead", "at": [0, 1]}, {"input": "left", "at": [-1, 0]}]}})");
    BlendTree::Playback playback = space.makePlayback();
    values[kMove] = 0.25F;
    values[kMove + 1] = 0.25F;
    evaluate(space, playback, 0.1F);
    EXPECT_FLOAT_EQ(getWeight("idle"), 0.5F);
    EXPECT_FLOAT_EQ(getWeight("right"), 0.25F);
    EXPECT_FLOAT_EQ(getWeight("ahead"), 0.25F);

    // A vector outside the points goes to the nearest place on the edge of their hull.
    values[kMove] = 2.0F;
    values[kMove + 1] = 0.0F;
    evaluate(space, playback, 0.1F);
    EXPECT_FLOAT_EQ(getWeight("right"), 1.0F);
}

TEST_F(BlendTreeTest, FiresAOneShotThatFadesInOverItsBaseAndOutBeforeItsClipEnds) {
    const BlendTree shot = parse(R"({"root": {"node": "oneShot", "base": "idle", "shot": "wave", "fire": "wave", "fadeIn": 0.2, "fadeOut": 0.2}})");
    BlendTree::Playback playback = shot.makePlayback();
    evaluate(shot, playback, 0.1F);
    EXPECT_FLOAT_EQ(getWeight("idle"), 1.0F);

    // The trigger fires the shot, which it consumes, and the shot keeps its time while its fade still shows nothing.
    values[kWave] = 1.0F;
    evaluate(shot, playback, 0.1F);
    EXPECT_EQ(values[kWave], 0.0F);
    EXPECT_FLOAT_EQ(getWeight("idle"), 1.0F);
    evaluate(shot, playback, 0.1F);
    EXPECT_NEAR(getWeight("wave"), 0.5F, kTolerance);
    EXPECT_NEAR(getWeight("idle"), 0.5F, kTolerance);

    // Before the end of the pass of its clip the shot fades out, and after it the base takes the whole weight again.
    evaluate(shot, playback, 0.6F);
    EXPECT_FLOAT_EQ(getWeight("wave"), 1.0F);
    evaluate(shot, playback, 0.1F);
    evaluate(shot, playback, 0.1F);
    EXPECT_NEAR(getWeight("wave"), 0.5F, kTolerance);
    EXPECT_NEAR(getWeight("idle"), 0.5F, kTolerance);
    evaluate(shot, playback, 0.1F);
    EXPECT_FLOAT_EQ(getWeight("idle"), 1.0F);
    EXPECT_EQ(leaves.size(), 1U);
}

// A shot fired again while it plays keeps the part of the pose that it holds, whole or halfway through its fades, and rises from there.
TEST_F(BlendTreeTest, KeepsThePartOfAOneShotThatFiresAgain) {
    const BlendTree shot = parse(R"({"root": {"node": "oneShot", "base": "idle", "shot": "wave", "fire": "wave", "fadeIn": 0.2, "fadeOut": 0.2}})");
    BlendTree::Playback playback = shot.makePlayback();
    values[kWave] = 1.0F;
    evaluate(shot, playback, 0.1F);
    evaluate(shot, playback, 0.0F);
    ASSERT_NEAR(getWeight("wave"), 0.5F, kTolerance);

    values[kWave] = 1.0F;
    evaluate(shot, playback, 0.1F);
    EXPECT_NEAR(getWeight("wave"), 0.5F, kTolerance);
    evaluate(shot, playback, 0.1F);
    EXPECT_NEAR(getWeight("wave"), 0.75F, kTolerance);
    evaluate(shot, playback, 0.3F);
    EXPECT_FLOAT_EQ(getWeight("wave"), 1.0F);

    values[kWave] = 1.0F;
    evaluate(shot, playback, 0.1F);
    EXPECT_FLOAT_EQ(getWeight("wave"), 1.0F);
    evaluate(shot, playback, 0.8F);
    EXPECT_FLOAT_EQ(getWeight("wave"), 1.0F);

    values[kWave] = 1.0F;
    evaluate(shot, playback, 0.1F);
    EXPECT_NEAR(getWeight("wave"), 0.5F, kTolerance);
}

TEST_F(BlendTreeTest, CrossfadesThePickOfASelectAndRestartsTheNewInput) {
    const BlendTree select = parse(R"({"root": {"node": "select", "inputs": ["sword", "bow"], "by": "speed", "fade": 0.2}})");
    BlendTree::Playback playback = select.makePlayback();
    evaluate(select, playback, 0.1F);
    EXPECT_FLOAT_EQ(getWeight("sword"), 1.0F);

    values[kSpeed] = 1.0F;
    evaluate(select, playback, 0.1F);
    EXPECT_FLOAT_EQ(getWeight("sword"), 1.0F);
    evaluate(select, playback, 0.1F);
    EXPECT_NEAR(getWeight("sword"), 0.5F, kTolerance);
    EXPECT_NEAR(getWeight("bow"), 0.5F, kTolerance);
    evaluate(select, playback, 0.1F);
    EXPECT_FLOAT_EQ(getWeight("bow"), 1.0F);
    EXPECT_EQ(leaves.size(), 1U);
}

TEST_F(BlendTreeTest, MultipliesTheMasksOfANodeAndTheNodesAboveIt) {
    const BlendTree masked = parse(R"({"root": {"node": "blend2", "mask": {"spine": 0.5, "head": 1}, "inputs": [{"node": "clip", "clip": "aim", "mask": {"spine": 1, "arm": 1}}, "idle"], "by": "speed"}})");
    BlendTree::Playback playback = masked.makePlayback();
    values[kSpeed] = 0.0F;
    evaluate(masked, playback, 0.1F);
    ASSERT_EQ(leaves.size(), 1U);
    ASSERT_NE(leaves.front().mask, nullptr);
    const BlendTree::Mask expected{{"spine", 0.5F}};
    EXPECT_EQ(*leaves.front().mask, expected);
}

TEST_F(BlendTreeTest, TakesInNamedTreesAndRefusesATreeInsideItself) {
    const BlendTree joined = parse(R"({"root": {"node": "tree", "tree": "move"}, "trees": {"move": {"node": "blend2", "inputs": ["walk", "run"], "by": "speed"}}})");
    BlendTree::Playback playback = joined.makePlayback();
    values[kSpeed] = 1.0F;
    evaluate(joined, playback, 0.1F);
    EXPECT_FLOAT_EQ(getWeight("run"), 1.0F);

    EXPECT_EQ(error(R"({"root": {"node": "tree", "tree": "a"}, "trees": {"a": {"node": "tree", "tree": "b"}, "b": {"node": "tree", "tree": "a"}}})"), "The key \"trees.b.tree\" of \"tree.json\" takes in the tree \"a\" inside itself, which would never end.");
    EXPECT_EQ(error(R"({"root": {"node": "tree", "tree": "c"}, "trees": {}})"), "The key \"root.tree\" of \"tree.json\" names no tree of \"trees\".");
    EXPECT_EQ(error(R"({"root": {"node": "blendSpace", "by": "move", "points": [{"input": "a", "at": [0, 0]}, {"input": "b", "at": [1, 0]}, {"input": "c", "at": [2, 0]}]}})"), "The key \"root.points\" of \"tree.json\" lies on one line, while a blend space of two dimensions needs three points or more that span an area.");
}

// A clip that plays backward starts at its end, also where a scale of the time turns it around, while a seek that the app asks for goes where it says.
TEST_F(BlendTreeTest, StartsAClipThatPlaysBackwardFromItsEnd) {
    static constexpr std::string_view kReversed = R"({"node": "clip", "clip": "wave", "speed": -1, "loop": "once"})";
    static constexpr std::string_view kTurned = R"({"node": "timeScale", "scale": -1, "input": {"node": "clip", "clip": "wave", "loop": "once"}})";
    for (const std::string_view clip : {kReversed, kTurned}) {
        const std::string shot = std::format(R"({{"root": {{"node": "oneShot", "base": "idle", "shot": {}, "fire": "wave", "fadeIn": 0, "fadeOut": 0}}}})", clip);
        const std::string select = std::format(R"({{"root": {{"node": "select", "inputs": ["idle", {}], "by": "speed", "fade": 0}}}})", clip);
        for (const std::string& text : {shot, select}) {
            const BlendTree tree = parse(text);
            BlendTree::Playback playback = tree.makePlayback();
            values[kSpeed] = 0.0F;
            values[kWave] = 0.0F;
            evaluate(tree, playback, 0.25F);
            values[kSpeed] = 1.0F;
            values[kWave] = 1.0F;
            evaluate(tree, playback, 0.25F);
            ASSERT_EQ(leaves.size(), 1U) << text;
            ASSERT_TRUE(leaves.front().seek.has_value()) << text;

            Playhead playhead;
            playhead.setLoop(leaves.front().loop);
            playhead.setSpeed(leaves.front().speed);
            playhead.start(1.0F);
            playhead.setTime(*leaves.front().seek);
            for (const float time : {0.75F, 0.5F, 0.25F, 0.0F}) {
                EXPECT_EQ(playhead.move(playhead.getSpeed() * 0.25F, {}), time == 0.0F) << text;
                EXPECT_FLOAT_EQ(playhead.getTime(), time) << text;
            }
        }

        const BlendTree sought = parse(std::format(R"({{"root": {{"node": "seek", "by": "speed", "input": {}}}}})", clip));
        BlendTree::Playback playback = sought.makePlayback();
        values[kSpeed] = 0.0F;
        evaluate(sought, playback, 0.25F);
        ASSERT_EQ(leaves.size(), 1U);
        EXPECT_EQ(leaves.front().seek, 0.0F);
    }
}

// A seek past the end of a clip wraps around a clip that loops and stops at the end of one that plays once, so one number seeks clips of any length.
TEST_F(BlendTreeTest, SeeksWithinTheLengthOfEachClip) {
    const BlendTree tree = parse(R"({"root": {"node": "seek", "by": "speed", "input": {"node": "add", "base": "walk", "additive": {"node": "clip", "clip": "wave", "loop": "once"}}}})");
    BlendTree::Playback playback = tree.makePlayback();
    values[kSpeed] = 2.25F;
    evaluate(tree, playback, 0.1F);
    ASSERT_EQ(leaves.size(), 2U);
    EXPECT_EQ(leaves[0].seek, 0.25F);
    EXPECT_EQ(leaves[1].seek, 1.0F);
    EXPECT_FLOAT_EQ(values[kSpeed], -1.0F);
}

} // namespace haylen::animation
