#include <gtest/gtest.h>

#include <cmath>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/animation/StateGraph.hpp"
#include "haylen/animation/StateGraphPlayer.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/math/Easing.hpp"

namespace haylen::animation {

class StateGraphPlayerTest : public ::testing::Test {
  protected:
    // A target that plays clips of one second each and records what the player asked of it, which blends trees when it is told to.
    class RecordingTarget final : public StateGraphPlayer::Target {
      public:
        struct Play {
            std::string clip;
            double share = 0.0;
            StateGraph::Fade fade{};
        };

        // A clip of the last blend by its name and weight.
        struct Blended {
            std::string clip;
            float weight = 0.0F;
            bool additive = false;
        };

        explicit RecordingTarget(bool blends = true) : blendsTrees(blends) {}

        [[nodiscard]] bool hasClip(std::string_view name) const override {
            return name != "missing";
        }
        [[nodiscard]] bool canBlend() const override {
            return blendsTrees;
        }
        [[nodiscard]] float getDuration(std::string_view) const override {
            return 1.0F;
        }
        [[nodiscard]] double getTime() const override {
            return time;
        }
        [[nodiscard]] double getElapsed() const override {
            return elapsed;
        }
        [[nodiscard]] float getCycleDuration() const override {
            return 1.0F;
        }
        void play(const std::string& clip, double share, const StateGraph::Fade& fade) override {
            plays.push_back({.clip = clip, .share = share, .fade = fade});
            time = share;
            elapsed = 0.0;
        }
        void blend(std::span<const BlendTree::Leaf> leaves, float weight) override {
            blended.clear();
            for (const BlendTree::Leaf& leaf : leaves) {
                blended.push_back({.clip = std::string(leaf.clip), .weight = leaf.weight, .additive = leaf.additive});
            }
            treeWeight = weight;
        }

        // The weight of a clip in the last blend, the sum of its leaves.
        [[nodiscard]] float getWeight(std::string_view clip) const {
            float sum = 0.0F;
            for (const Blended& leaf : blended) {
                sum += leaf.clip == clip ? leaf.weight : 0.0F;
            }

            return sum;
        }

        void advance(float seconds) {
            elapsed += static_cast<double>(seconds);
            time = elapsed - std::floor(elapsed);
        }

        std::vector<Play> plays;
        std::vector<Blended> blended;
        float treeWeight = 0.0F;
        double time = 0.0;
        double elapsed = 0.0;

      private:
        bool blendsTrees;
    };

    [[nodiscard]] static StateGraph describe(const char* description) {
        const core::Json document = core::Json::parse(description);
        return StateGraph::parse(core::JsonReader(document, "graph.animgraph"));
    }

    [[nodiscard]] static std::shared_ptr<const StateGraph> parse(const char* description) {
        return std::make_shared<const StateGraph>(describe(description));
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

// A sprite that walked in place for months and turns goes on from the same frame of its new direction.
TEST_F(StateGraphPlayerTest, CarriesTheTimeOfABlendSpaceAfterMonths) {
    // clang-format off
    const std::shared_ptr<const StateGraph> graph = parse(R"({
        "parameters": {"move": [0, 0]},
        "states": {"walk": {"by": "move", "points": [{"clip": "right", "at": [1, 0]}, {"clip": "left", "at": [-1, 0]}]}}
    })");
    // clang-format on
    const auto target = std::make_shared<RecordingTarget>();
    StateGraphPlayer player(graph, target);
    target->time = 8'388'608.25;
    player.setVector("move", {-1.0F, 0.0F});
    player.update(0.0F);
    EXPECT_EQ(player.getClip(), "left");
    EXPECT_EQ(target->plays.back().share, 8'388'608.25);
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

// A sprite animator counts its time past the end of a pass, whose share alone reaches the next clip, so the exit time of the next state starts over.
TEST_F(StateGraphPlayerTest, AFadeThatSyncsHandsOverTheShareOfOnePass) {
    const std::shared_ptr<const StateGraph> graph = parse(R"({"parameters": {"run": false}, "states": {"walk": {"clip": "walk"}, "run": {"clip": "run"}}, "initial": "walk", "transitions": [{"from": "walk", "to": "run", "when": "run", "sync": true}]})");
    const auto target = std::make_shared<RecordingTarget>();
    StateGraphPlayer player(graph, target);

    target->advance(3.25F);
    target->time = target->elapsed;
    player.setBoolean("run", true);
    player.update(3.25F);
    EXPECT_EQ(target->plays.back().clip, "run");
    EXPECT_FLOAT_EQ(target->plays.back().share, 0.25F);
}

// The tree of an idle character plays for months in an app that stays open, and a fade that syncs still takes over where its clip stands.
TEST_F(StateGraphPlayerTest, SyncsWithATreeThatPlayedForMonths) {
    const std::shared_ptr<const StateGraph> graph = parse(R"({"parameters": {"run": false}, "states": {"walk": {"tree": "walk"}, "run": {"clip": "run"}}, "initial": "walk", "transitions": [{"from": "walk", "to": "run", "when": "run", "sync": true}]})");
    const auto target = std::make_shared<RecordingTarget>();
    StateGraphPlayer player(graph, target);

    player.update(8'388'608.0F);
    player.update(0.125F);
    EXPECT_EQ(player.getStateTime(), 8'388'608.125);
    player.setBoolean("run", true);
    player.update(0.125F);
    EXPECT_EQ(target->plays.back().clip, "run");
    EXPECT_EQ(target->plays.back().share, 0.25F);
}

TEST_F(StateGraphPlayerTest, ExplainsBadGraphsAndTargets) {
    // clang-format off
    const auto error = [](const char* description) {
        try {
            static_cast<void>(parse(description));
        } catch (const std::invalid_argument& failure) {
            return std::string(failure.what());
        }

        return std::string();
    };
    // clang-format on
    EXPECT_EQ(error(R"({"states": {"walk": {"clip": "walk", "points": []}}})"), "The key \"states.walk\" of \"graph.animgraph\" plays a \"clip\", the \"points\" of a blend space or a \"tree\", or holds a \"machine\", one of them.");
    EXPECT_EQ(error(R"({"states": {"any": {"clip": "idle"}}})"), "The key \"states.any\" of \"graph.animgraph\" needs another name, since no state takes the name \"any\", which a transition from every other state names, an empty name or a \"/\", which joins the names of machines and their states.");
    EXPECT_EQ(error(R"({"parameters": {"speed": 0}, "states": {"walk": {"by": "speed", "points": []}}})"), "The key \"states.walk.by\" of \"graph.animgraph\" needs the name of a vector parameter, not \"speed\".");
    EXPECT_EQ(error(R"({"parameters": {"move": [0, 0]}, "states": {"walk": {"by": "move", "points": [{"clip": "a", "at": [1, 0]}]}}})"), "The key \"states.walk.points\" of \"graph.animgraph\" needs a list of two points or more, not [{\"at\":[1,0],\"clip\":\"a\"}].");
    EXPECT_EQ(error(R"({"states": {"idle": {"clip": "idle"}}, "transitions": [{"to": "idle", "sync": 1}]})"), "The key \"transitions[0].sync\" of \"graph.animgraph\" needs true or false, not 1.");
    EXPECT_EQ(error(R"({"states": {"idle": {"clip": "idle"}}, "transitions": [{"to": "walk"}]})"), "The key \"transitions[0].to\" of \"graph.animgraph\" names no state or machine of the graph.");
    EXPECT_EQ(error(R"({"parameters": {"move": [0, 0]}, "states": {"walk": {"by": "move", "points": [{"clip": "a", "at": [1, 0]}, {"clip": "b", "at": [0, 0]}]}}})"), "The key \"states.walk.points[1].at\" of \"graph.animgraph\" points nowhere, while a directional blend space picks its points by their directions.");
    EXPECT_EQ(error(R"({"states": {"idle": {"clip": "idle", "speed": 2}}})"), "The key \"states.idle\" of \"graph.animgraph\" has the unknown key \"speed\". It takes \"clip\", \"points\", \"by\", \"tree\" or \"machine\".");

    const std::shared_ptr<const StateGraph> graph = parse(R"({"states": {"idle": {"clip": "missing"}}})");
    EXPECT_THROW(StateGraphPlayer(graph, std::make_shared<RecordingTarget>()), std::invalid_argument);
    EXPECT_THROW(StateGraphPlayer(graph, nullptr), std::invalid_argument);

    // A target that shows one clip at a time plays no tree.
    const std::shared_ptr<const StateGraph> blended = parse(R"({"parameters": {"speed": 0}, "states": {"move": {"tree": {"node": "blend2", "inputs": ["walk", "run"], "by": "speed"}}}})");
    EXPECT_THROW(StateGraphPlayer(blended, std::make_shared<RecordingTarget>(false)), std::invalid_argument);
}

TEST_F(StateGraphPlayerTest, BlendsTheTreeOfAStateAndCrossfadesItWithTheClipOfTheStateBefore) {
    // clang-format off
    const std::shared_ptr<const StateGraph> graph = parse(R"({
        "parameters": {"speed": 0.25, "moving": false},
        "initial": "idle",
        "states": {"idle": {"clip": "idle"}, "move": {"tree": {"node": "blend2", "inputs": ["walk", "run"], "by": "speed"}}},
        "transitions": [{"from": "idle", "to": "move", "when": "moving", "fade": 0.5}]
    })");
    // clang-format on
    const auto target = std::make_shared<RecordingTarget>();
    StateGraphPlayer player(graph, target);
    EXPECT_TRUE(target->blended.empty());

    // The tree comes in over the fade, while the clip of the idle state keeps the rest of the weight.
    player.setBoolean("moving", true);
    player.update(0.1F);
    EXPECT_EQ(player.getState(), "move");
    player.update(0.25F);
    EXPECT_FLOAT_EQ(target->treeWeight, 0.5F);
    EXPECT_FLOAT_EQ(target->getWeight("walk"), 0.375F);
    EXPECT_FLOAT_EQ(target->getWeight("run"), 0.125F);

    // Once in, the tree takes the whole weight, and its heaviest clip names the clip of the player.
    player.setNumber("speed", 0.75F);
    player.update(0.5F);
    EXPECT_FLOAT_EQ(target->treeWeight, 1.0F);
    EXPECT_FLOAT_EQ(target->getWeight("run"), 0.75F);
    EXPECT_EQ(player.getClip(), "run");
}

// A press while one tree fades into another fires the shot of both, so the character still attacks once the fade ends.
TEST_F(StateGraphPlayerTest, FiresTheShotsOfBothTreesOfACrossfade) {
    // clang-format off
    const std::shared_ptr<const StateGraph> graph = parse(R"({
        "parameters": {"running": false, "attack": "trigger"},
        "initial": "walk",
        "states": {
            "walk": {"tree": {"node": "oneShot", "base": "walk", "shot": "hit", "fire": "attack", "fadeIn": 0}},
            "run": {"tree": {"node": "oneShot", "base": "run", "shot": "slash", "fire": "attack", "fadeIn": 0}}
        },
        "transitions": [{"from": "walk", "to": "run", "when": "running", "fade": 0.4}]
    })");
    // clang-format on
    const auto target = std::make_shared<RecordingTarget>();
    StateGraphPlayer player(graph, target);
    player.setBoolean("running", true);
    player.trigger("attack");
    player.update(0.1F);
    player.update(0.2F);
    EXPECT_FLOAT_EQ(target->getWeight("hit"), 0.5F);
    EXPECT_FLOAT_EQ(target->getWeight("slash"), 0.5F);
}

// The shares of the trees go on from where they stand when a transition turns back halfway, so the character never drops toward its rest pose.
TEST_F(StateGraphPlayerTest, TurnsBackHalfwayThroughACrossfadeOfTreesWithoutAJump) {
    // clang-format off
    const std::shared_ptr<const StateGraph> graph = parse(R"({
        "parameters": {"running": false},
        "initial": "walk",
        "states": {"walk": {"tree": "walk"}, "run": {"tree": "run"}},
        "transitions": [{"from": "walk", "to": "run", "when": "running", "fade": 0.4}, {"from": "run", "to": "walk", "when": "not running", "fade": 0.4}]
    })");
    // clang-format on
    const auto target = std::make_shared<RecordingTarget>();
    StateGraphPlayer player(graph, target);
    player.setBoolean("running", true);
    player.update(0.1F);
    player.update(0.1F);
    EXPECT_FLOAT_EQ(target->getWeight("walk"), 0.75F);

    player.setBoolean("running", false);
    player.update(0.0F);
    EXPECT_EQ(player.getState(), "walk");
    EXPECT_FLOAT_EQ(target->getWeight("walk"), 0.75F);
    EXPECT_FLOAT_EQ(target->getWeight("run"), 0.25F);
    player.update(0.2F);
    EXPECT_FLOAT_EQ(target->getWeight("walk"), 0.875F);
    EXPECT_FLOAT_EQ(target->treeWeight, 1.0F);
}

// The exit time of a tree counts what its clip played, so a clip that stood still plays its whole pass once its speed comes back.
TEST_F(StateGraphPlayerTest, CountsTheExitTimeOfATreeAtTheSpeedItsClipHad) {
    // clang-format off
    const std::shared_ptr<const StateGraph> graph = parse(R"({
        "parameters": {"pace": 0, "slope": 0},
        "initial": "climb",
        "states": {"climb": {"tree": {"node": "timeScale", "input": "climb", "by": "pace"}}, "rest": {"clip": "rest"}},
        "transitions": [{"from": "climb", "to": "rest", "atEnd": true, "when": "slope > -0.5"}]
    })");
    // clang-format on
    StateGraphPlayer player(graph, std::make_shared<RecordingTarget>());
    player.update(5.0F);
    player.setNumber("pace", 1.0F);
    player.update(0.25F);
    player.update(0.5F);
    EXPECT_EQ(player.getState(), "climb");
    player.update(0.6F);
    EXPECT_EQ(player.getState(), "rest");
}

TEST_F(StateGraphPlayerTest, TakesTheTransitionOfTheHighestPriorityAndOfTheOuterMachineFirst) {
    // clang-format off
    const std::shared_ptr<const StateGraph> graph = parse(R"({
        "parameters": {"hit": false},
        "initial": "ground",
        "states": {
            "ground": {"machine": {"initial": "idle", "states": {"idle": {"clip": "idle"}, "stagger": {"clip": "stagger"}}, "transitions": [{"from": "idle", "to": "stagger", "when": "hit"}]}},
            "fall": {"clip": "fall"},
            "dead": {"clip": "dead"}
        },
        "transitions": [{"from": "ground", "to": "fall", "when": "hit"}, {"from": "ground", "to": "dead", "when": "hit", "priority": 2}]
    })");
    // clang-format on
    const auto target = std::make_shared<RecordingTarget>();
    StateGraphPlayer player(graph, target);
    EXPECT_EQ(player.getState(), "ground/idle");

    // The transition of priority 2 wins over the one before it in the file, and both of the outer machine win over the one inside it.
    player.setBoolean("hit", true);
    player.update(0.1F);
    EXPECT_EQ(player.getState(), "dead");

    // Entering a machine enters its initial state.
    player.enter("ground");
    EXPECT_EQ(player.getState(), "ground/idle");
    EXPECT_EQ(graph->getTransitions().front().priority, 2);
}

TEST_F(StateGraphPlayerTest, TravelsAlongTheFewestTransitionsWhateverTheirConditionsSay) {
    // clang-format off
    const std::shared_ptr<const StateGraph> graph = parse(R"({
        "parameters": {"go": false},
        "initial": "sit",
        "states": {"sit": {"clip": "sit"}, "stand": {"clip": "stand"}, "walk": {"clip": "walk"}, "wave": {"clip": "wave"}},
        "transitions": [
            {"from": "sit", "to": "stand", "when": "go", "atEnd": true},
            {"from": "stand", "to": "walk", "when": "go"},
            {"from": "stand", "to": "wave", "when": "go"},
            {"from": "walk", "to": "sit", "when": "go"}
        ]
    })");
    // clang-format on
    const auto target = std::make_shared<RecordingTarget>();
    StateGraphPlayer player(graph, target);
    player.travel("wave");
    EXPECT_TRUE(player.isTraveling());

    // The first step waits for the exit time of its state, and the next takes the following update.
    target->advance(0.5F);
    player.update(0.5F);
    EXPECT_EQ(player.getState(), "sit");
    target->advance(0.5F);
    player.update(0.5F);
    EXPECT_EQ(player.getState(), "stand");
    player.update(0.1F);
    EXPECT_EQ(player.getState(), "wave");
    EXPECT_FALSE(player.isTraveling());
    EXPECT_THROW(player.travel("sit"), std::invalid_argument);
}

TEST_F(StateGraphPlayerTest, FollowsAReplacedGraphFromTheStateItPlays) {
    // clang-format off
    const auto graph = std::make_shared<StateGraph>(describe(R"({
        "parameters": {"speed": 0, "moving": false},
        "initial": "idle",
        "states": {"idle": {"clip": "idle"}, "walk": {"clip": "walk"}},
        "transitions": [{"from": "idle", "to": "walk", "when": "moving"}]
    })"));
    // clang-format on
    const auto target = std::make_shared<RecordingTarget>();
    StateGraphPlayer player(graph, target);
    std::vector<std::string> changes;
    const core::Connection listening = player.stateChanged.connect([&changes](std::string_view from, std::string_view to) { changes.push_back(std::string(from) + ">" + std::string(to)); });
    player.setNumber("speed", 2.0F);
    player.setBoolean("moving", true);
    player.update(0.1F);
    target->advance(0.5F);
    EXPECT_EQ(changes, (std::vector<std::string>{"idle>walk"}));
    changes.clear();
    const std::size_t plays = target->plays.size();

    // The state of the same path keeps its clip and its time, and a parameter of the same name and kind keeps its value.
    // clang-format off
    graph->replace(describe(R"({
        "parameters": {"speed": 0, "moving": 0},
        "initial": "idle",
        "states": {"rest": {"clip": "rest"}, "idle": {"clip": "idle"}, "walk": {"clip": "walk"}},
        "transitions": [{"from": "walk", "to": "rest", "when": "moving > 3"}]
    })"));
    // clang-format on
    EXPECT_EQ(player.getState(), "walk");
    EXPECT_EQ(target->plays.size(), plays);
    EXPECT_FLOAT_EQ(player.getNumber("speed"), 2.0F);
    EXPECT_FLOAT_EQ(player.getNumber("moving"), 0.0F);
    EXPECT_TRUE(changes.empty());

    // A state that plays another clip now starts it at the share of the pass the clip before reached.
    graph->replace(describe(R"({"parameters": {"speed": 0}, "initial": "idle", "states": {"idle": {"clip": "idle"}, "walk": {"clip": "stride"}}})"));
    EXPECT_EQ(player.getClip(), "stride");
    EXPECT_FLOAT_EQ(target->plays.back().share, 0.5F);

    // A graph without the state enters its initial state and tells it.
    graph->replace(describe(R"({"initial": "stand", "states": {"stand": {"clip": "stand"}}})"));
    EXPECT_EQ(player.getState(), "stand");
    EXPECT_EQ(player.getClip(), "stand");
    ASSERT_EQ(changes.size(), 1U);
    EXPECT_EQ(changes.front(), "walk>stand");

    // A graph that the target cannot play fails before anything changes.
    EXPECT_THROW(graph->replace(describe(R"({"states": {"idle": {"clip": "missing"}}})")), std::invalid_argument);
    EXPECT_EQ(graph->getStates().front().name, "stand");
    EXPECT_EQ(player.getState(), "stand");
}

// The first player hears its new state while a replacement goes on, and its listener moves the other one.
TEST_F(StateGraphPlayerTest, MovesEveryPlayerBeforeItReportsTheStatesOfAReplacedGraph) {
    const auto graph = std::make_shared<StateGraph>(describe(R"({"initial": "idle", "states": {"rest": {"clip": "rest"}, "idle": {"clip": "idle"}}})"));
    StateGraphPlayer first(graph, std::make_shared<RecordingTarget>());
    StateGraphPlayer second(graph, std::make_shared<RecordingTarget>());
    std::vector<std::string> changes;
    // clang-format off
    const core::Connection moving = first.stateChanged.connect([&](std::string_view, std::string_view) {
        changes.push_back(second.getState());
        second.update(0.1F);
    });
    const core::Connection listening = second.stateChanged.connect([&](std::string_view from, std::string_view to) {
        changes.push_back(std::string(from) + ">" + std::string(to));
    });
    // clang-format on

    graph->replace(describe(R"({"initial": "stand", "states": {"stand": {"clip": "stand"}}})"));
    EXPECT_EQ(changes, (std::vector<std::string>{"stand", "idle>stand"}));
}

} // namespace haylen::animation
