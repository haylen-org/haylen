#include <gtest/gtest.h>

#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/animation/StateGraph.hpp"
#include "haylen/animation/StateGraphPlayer.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/math/Easing.hpp"

namespace haylen::animation {

class StateGraphPlayerTest : public ::testing::Test {
  protected:
    // A target that plays clips of one second each and records what the player asked of it.
    class RecordingTarget final : public StateGraphPlayer::Target {
      public:
        struct Play {
            std::string clip;
            float share = 0.0F;
            StateGraph::Fade fade{};
        };

        [[nodiscard]] bool hasClip(std::string_view name) const override {
            return name != "missing";
        }
        [[nodiscard]] float getTime() const override {
            return time;
        }
        [[nodiscard]] float getElapsed() const override {
            return elapsed;
        }
        [[nodiscard]] float getCycleDuration() const override {
            return 1.0F;
        }
        void play(const std::string& clip, float share, const StateGraph::Fade& fade) override {
            plays.push_back({.clip = clip, .share = share, .fade = fade});
            time = share;
            elapsed = 0.0F;
        }

        void advance(float seconds) {
            elapsed += seconds;
            time = elapsed - static_cast<float>(static_cast<int>(elapsed));
        }

        std::vector<Play> plays;
        float time = 0.0F;
        float elapsed = 0.0F;
    };

    [[nodiscard]] static std::shared_ptr<const StateGraph> parse(const char* description) {
        return std::make_shared<const StateGraph>(StateGraph::parse(core::Json::parse(description)));
    }
};

TEST_F(StateGraphPlayerTest, PicksThePointOfABlendSpaceByDirectionWithHysteresis) {
    // clang-format off
    const std::shared_ptr<const StateGraph> graph = parse(R"({
        "parameters": {"move": [0, 0]},
        "states": {"walk": {"by": "move", "points": [{"clip": "right", "at": [1, 0]}, {"clip": "up", "at": [0, 1]}, {"clip": "left", "at": [-1, 0]}, {"clip": "down", "at": [0, -1]}]}}
    })");
    // clang-format on
    const auto target = std::make_shared<RecordingTarget>();
    StateGraphPlayer player(graph, target);
    EXPECT_EQ(player.getClip(), "right");

    // A direction just past the middle between two points keeps the point that plays, and a clear turn changes it while the time of the pass carries over.
    target->advance(0.25F);
    player.setVector("move", {1.0F, 1.1F});
    player.update(0.1F);
    EXPECT_EQ(player.getClip(), "right");
    player.setVector("move", {0.2F, 1.0F});
    player.update(0.1F);
    EXPECT_EQ(player.getClip(), "up");
    EXPECT_FLOAT_EQ(target->plays.back().share, 0.25F);

    // No direction keeps the point that faces where the character last faced.
    player.setVector("move", {0.0F, 0.0F});
    player.update(0.1F);
    EXPECT_EQ(player.getClip(), "up");
}

TEST_F(StateGraphPlayerTest, WaitsForTheExitTimeOfAClipThatLoops) {
    const std::shared_ptr<const StateGraph> graph = parse(R"({"states": {"swing": {"clip": "swing"}, "rest": {"clip": "rest"}}, "initial": "swing", "transitions": [{"from": "swing", "to": "rest", "atEnd": true, "fade": 0.2}]})");
    const auto target = std::make_shared<RecordingTarget>();
    StateGraphPlayer player(graph, target);

    // The time of a looping clip wraps, while the exit time counts the seconds it played.
    target->advance(0.9F);
    player.update(0.9F);
    EXPECT_EQ(player.getState(), "swing");
    target->advance(0.2F);
    player.update(0.2F);
    EXPECT_EQ(player.getState(), "rest");
    EXPECT_FLOAT_EQ(target->plays.back().fade.seconds, 0.2F);
}

TEST_F(StateGraphPlayerTest, HandsTheTargetTheCurveOfAFadeAndEntersAtTheShareOfAFadeThatSyncs) {
    const std::shared_ptr<const StateGraph> graph = parse(R"({"parameters": {"speed": 0}, "states": {"walk": {"clip": "walk"}, "run": {"clip": "run"}}, "initial": "walk", "transitions": [{"from": "walk", "to": "run", "when": "speed > 2", "fade": 0.3, "curve": "sineInOut", "sync": true}, {"from": "run", "to": "walk", "when": "speed <= 2", "fade": 0.3}]})");
    const auto target = std::make_shared<RecordingTarget>();
    StateGraphPlayer player(graph, target);

    // The run enters at the share of a pass the walk reached, with the curve of its fade.
    target->advance(0.4F);
    player.setNumber("speed", 3.0F);
    player.update(0.4F);
    EXPECT_EQ(target->plays.back().clip, "run");
    EXPECT_FLOAT_EQ(target->plays.back().share, 0.4F);
    EXPECT_EQ(target->plays.back().fade.curve, math::Easing::Type::SineInOut);
    EXPECT_TRUE(target->plays.back().fade.sync);

    // A fade that does not sync starts its clip from the start, along a straight line.
    target->advance(0.3F);
    player.setNumber("speed", 1.0F);
    player.update(0.3F);
    EXPECT_FLOAT_EQ(target->plays.back().share, 0.0F);
    EXPECT_EQ(target->plays.back().fade.curve, math::Easing::Type::Linear);
    EXPECT_FALSE(target->plays.back().fade.sync);
}

TEST_F(StateGraphPlayerTest, ExplainsBadGraphsAndTargets) {
    // clang-format off
    const auto error = [](const char* description) {
        try {
            (void)parse(description);
        } catch (const std::invalid_argument& failure) {
            return std::string(failure.what());
        }

        return std::string();
    };
    // clang-format on
    EXPECT_EQ(error(R"({"states": {"walk": {"clip": "walk", "points": []}}})"), "The state \"walk\" plays a \"clip\" or the \"points\" of a blend space, one of the two.");
    EXPECT_EQ(error(R"({"states": {"any": {"clip": "idle"}}})"), "No state takes the name \"any\", since a transition from \"any\" leaves every other state.");
    EXPECT_EQ(error(R"({"parameters": {"speed": 0}, "states": {"walk": {"by": "speed", "points": []}}})"), "The blend space of the state \"walk\" needs \"by\", the name of a vector parameter.");
    EXPECT_EQ(error(R"({"parameters": {"move": [0, 0]}, "states": {"walk": {"by": "move", "points": [{"clip": "a", "at": [1, 0]}]}}})"), "The blend space of the state \"walk\" needs a list of two points or more in \"points\".");
    EXPECT_EQ(error(R"({"states": {"idle": {"clip": "idle"}}, "transitions": [{"to": "idle", "curve": "wobbly"}]})"), "The transition 1 needs a \"curve\" that names an easing, such as \"sineInOut\".");
    EXPECT_EQ(error(R"({"states": {"idle": {"clip": "idle"}}, "transitions": [{"to": "idle", "sync": 1}]})"), "The transition 1 needs a \"sync\" of true or false.");
    EXPECT_EQ(error(R"({"parameters": {"move": [0, 0]}, "states": {"walk": {"by": "move", "points": [{"clip": "a", "at": [1, 0]}, {"clip": "b", "at": [0, 0]}]}}})"), "The point 2 of the state \"walk\" needs a \"clip\" and \"at\", a vector of two numbers that points away from zero, since a blend space picks its points by their directions.");

    const std::shared_ptr<const StateGraph> graph = parse(R"({"states": {"idle": {"clip": "missing"}}})");
    EXPECT_THROW(StateGraphPlayer(graph, std::make_shared<RecordingTarget>()), std::invalid_argument);
    EXPECT_THROW(StateGraphPlayer(graph, nullptr), std::invalid_argument);
}

} // namespace haylen::animation
