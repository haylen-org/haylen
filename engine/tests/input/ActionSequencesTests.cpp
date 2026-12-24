#include <gtest/gtest.h>

#include <cstdint>
#include <initializer_list>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>

#include "haylen/core/Json.hpp"
#include "haylen/input/ActionMap.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/input/Playback.hpp"
#include "haylen/input/Recording.hpp"
#include "haylen/input/VirtualInput.hpp"

namespace haylen::input {

// The actions of a fighter on fixed steps of 60 hertz: defend, the four directions without a buffer, jump and attack, whose presses last ten steps, and the sequences that they press.
class ActionSequencesTest : public ::testing::Test {
  protected:
    static constexpr float kStep = 1.0F / 60.0F;

    void SetUp() override {
        // clang-format off
        map.load(core::Json::parse(R"({
            "actions": [
                {"name": "defend", "type": "button", "bindings": ["virtual:defend"], "buffer": 0.15},
                {"name": "up", "type": "button", "bindings": ["virtual:up"]},
                {"name": "down", "type": "button", "bindings": ["virtual:down"]},
                {"name": "left", "type": "button", "bindings": ["virtual:left"]},
                {"name": "right", "type": "button", "bindings": ["virtual:right"]},
                {"name": "jump", "type": "button", "bindings": ["virtual:jump"], "buffer": 0.15},
                {"name": "attack", "type": "button", "bindings": ["virtual:attack"], "buffer": 0.15},
                {"name": "run", "type": "button", "buffer": 0.15, "trigger": {"type": "sequence", "actions": ["right", "right"], "seconds": 0.15, "priority": 1}},
                {"name": "jumpAttack", "type": "button", "buffer": 0.15, "trigger": {"type": "sequence", "actions": ["jump", "attack"], "seconds": 0, "priority": 2}},
                {"name": "uppercut", "type": "button", "buffer": 0.15, "trigger": {"type": "sequence", "actions": ["up", "attack"], "seconds": 0.2, "priority": 3}},
                {"name": "upSpecial", "type": "button", "trigger": {"type": "sequence", "actions": ["defend", "up", "attack"], "seconds": 0.5, "priority": 4}}
            ],
            "directions": {"back": "left", "forward": "right"}
        })"));
        // clang-format on
    }

    // Holds exactly the buttons for one fixed step.
    void step(std::initializer_list<std::string_view> down) {
        virtualInput.clear();
        for (const std::string_view name : down) {
            virtualInput.setButton(name, true);
        }

        map.update(input, virtualInput, false);
        map.beginStep(kStep);
    }

    // Presses the buttons for one step, lets go for the next one and leaves the steps after that empty.
    void tap(std::initializer_list<std::string_view> down, int idleSteps = 0) {
        step(down);
        for (int index = 0; index <= idleSteps; ++index) {
            step({});
        }
    }

    ActionMap map;
    Input input;
    VirtualInput virtualInput;
};

TEST_F(ActionSequencesTest, RunsOnADoubleTapWithinItsSeconds) {
    tap({"right"}, 7);
    step({"right"});
    EXPECT_TRUE(map.isStepPressed("run"));
    EXPECT_TRUE(map.isStepDown("run"));
    step({});
    EXPECT_TRUE(map.isStepReleased("run"));
    EXPECT_FALSE(map.isStepDown("run"));

    // A tenth step between the taps is too late, and another named press between them breaks the sequence.
    tap({}, 20);
    tap({"right"}, 8);
    step({"right"});
    EXPECT_TRUE(map.isStepPressed("right"));
    EXPECT_FALSE(map.isStepPressed("run"));
    tap({}, 20);
    tap({"right"});
    tap({"up"});
    step({"right"});
    EXPECT_FALSE(map.isStepPressed("run"));
}

TEST_F(ActionSequencesTest, PressesTheHighestPriorityOfAStepAndTakesThePressesItNames) {
    step({"jump", "attack"});
    EXPECT_TRUE(map.isStepPressed("jumpAttack"));
    EXPECT_FALSE(map.consumePress("jump"));
    EXPECT_FALSE(map.consumePress("attack"));
    EXPECT_TRUE(map.consumePress("jumpAttack"));

    // The uppercut and the up special complete on the same step, and the special has the higher priority.
    tap({}, 20);
    tap({"defend"});
    tap({"up"});
    step({"attack"});
    EXPECT_TRUE(map.isStepPressed("upSpecial"));
    EXPECT_FALSE(map.isStepPressed("uppercut"));

    // The chord needs both presses on one step, so a jump and a later attack press the attack alone.
    tap({}, 20);
    tap({"jump"});
    step({"attack"});
    EXPECT_FALSE(map.isStepPressed("jumpAttack"));
    EXPECT_TRUE(map.consumePress("attack"));
}

TEST_F(ActionSequencesTest, KeepsAPressForItsBufferExceptWhileFrozen) {
    tap({"attack"}, 8);
    EXPECT_TRUE(map.consumePress("attack"));
    tap({"attack"}, 9);
    EXPECT_FALSE(map.consumePress("attack"));

    // A frozen map keeps a buffered press, while a direction lasts only the step it was pressed on.
    map.setFrozen(true);
    EXPECT_TRUE(map.isFrozen());
    tap({"attack"}, 20);
    EXPECT_TRUE(map.consumePress("attack"));
    step({"left"});
    step({});
    EXPECT_FALSE(map.consumePress("left"));
}

TEST_F(ActionSequencesTest, FollowsTheFacing) {
    map.setFacing(-1);
    EXPECT_EQ(map.getFacing(), -1);
    tap({"right"});
    step({"right"});
    EXPECT_FALSE(map.isStepPressed("run"));
    step({});
    tap({"left"});
    step({"left"});
    EXPECT_TRUE(map.isStepPressed("run"));
}

TEST_F(ActionSequencesTest, ReplaysTheMasksOfARecording) {
    auto recording = std::make_shared<Recording>(Recording::Header{.buttons = {"defend", "up", "attack"}});
    for (const std::uint32_t mask : {1U, 0U, 2U, 0U, 4U, 4U}) {
        recording->write(0, mask);
        recording->advance();
    }

    auto playback = std::make_shared<Playback>(recording);
    EXPECT_THROW(map.play(playback, 1), std::invalid_argument);
    map.play(playback, 0);
    EXPECT_TRUE(map.isPlaying());

    // The bindings of the played actions read as up, so only the recording presses them.
    for (int index = 0; index < 4; ++index) {
        step({"attack"});
        EXPECT_FALSE(map.isStepPressed("attack"));
        EXPECT_FLOAT_EQ(map.getValue("attack"), 0.0F);
        playback->advance();
    }

    step({"attack"});
    EXPECT_TRUE(map.isStepPressed("upSpecial"));
    playback->advance();
    step({"attack"});
    EXPECT_TRUE(map.isStepDown("attack"));
    EXPECT_FALSE(map.isStepPressed("attack"));

    // A stopped map gives the actions back to their bindings, which wait until the held button lets go.
    map.stop();
    EXPECT_FALSE(map.isPlaying());
    step({"attack"});
    EXPECT_FALSE(map.isStepDown("attack"));
    step({});
    step({"attack"});
    EXPECT_TRUE(map.isStepPressed("attack"));
}

TEST_F(ActionSequencesTest, SavesAndRejectsSequences) {
    const core::Json saved = map.save();
    EXPECT_EQ(saved.at("directions"), core::Json::parse(R"({"back": "left", "forward": "right"})"));
    EXPECT_EQ(saved.at("actions").at(8).at("trigger"), core::Json::parse(R"({"type": "sequence", "actions": ["jump", "attack"], "seconds": 0.0, "priority": 2})"));

    // clang-format off
    const auto message = [](std::string_view entry) {
        try {
            ActionMap other;
            other.define(ActionMap::Action::fromJson(core::Json::parse(entry)));
        } catch (const std::invalid_argument& error) {
            return std::string(error.what());
        }

        return std::string();
    };
    // clang-format on
    EXPECT_EQ(message(R"({"name": "a", "type": "button", "trigger": {"type": "sequence", "actions": ["b"]}})"), "A \"sequence\" trigger needs \"seconds\", a number from 0 that its presses fit in.");
    EXPECT_EQ(message(R"({"name": "a", "type": "button", "trigger": {"type": "sequence", "seconds": 1}})"), "A \"sequence\" trigger needs \"actions\", a list of the names of the actions that it presses in order.");
    EXPECT_EQ(message(R"({"name": "a", "type": "button", "trigger": {"type": "press", "priority": 1}})"), "Only a \"sequence\" trigger takes \"priority\".");
    EXPECT_EQ(message(R"({"name": "a", "type": "button", "bindings": ["key:a"], "trigger": {"type": "sequence", "actions": ["b"], "seconds": 1}})"), "The sequence action \"a\" takes no bindings, since the actions it names press it.");
    EXPECT_EQ(message(R"({"name": "a", "type": "button", "trigger": {"type": "sequence", "actions": ["b", "a"], "seconds": 1}})"), "The sequence of the action \"a\" names the action itself. Name the actions that it presses in order.");
    EXPECT_EQ(message(R"({"name": "a", "type": "button", "trigger": {"type": "sequence", "actions": ["b", "b", "b", "b", "b", "b", "b", "b", "b", "b", "b", "b", "b", "b", "b", "b", "b"], "seconds": 1}})"), "The trigger of the action \"a\" names more than 16 actions.");

    EXPECT_THROW(map.setDirections(ActionMap::Directions{.back = "left", .forward = "left"}), std::invalid_argument);
    EXPECT_THROW(map.load(core::Json::parse(R"({"actions": [], "directions": {"back": "left"}})")), std::invalid_argument);
    map.setDirections(std::nullopt);
    EXPECT_FALSE(map.save().contains("directions"));
}

// The press that starts a replay in its frame belongs to the time before it, so no step after the replay finds it.
TEST_F(ActionSequencesTest, AReplayDropsThePressThatStartedIt) {
    auto recording = std::make_shared<Recording>(Recording::Header{.buttons = {"attack"}});
    recording->write(0, 0U);
    recording->advance();

    virtualInput.setButton("attack", true);
    map.update(input, virtualInput, false);
    map.play(std::make_shared<Playback>(recording), 0);
    step({});
    map.stop();
    step({});
    EXPECT_FALSE(map.isStepPressed("attack"));
    EXPECT_FALSE(map.isStepReleased("attack"));
    EXPECT_FALSE(map.consumePress("attack"));
}

} // namespace haylen::input
