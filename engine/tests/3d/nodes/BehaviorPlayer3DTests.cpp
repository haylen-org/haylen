#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/3d/nodes/BehaviorGraph3D.hpp"
#include "haylen/3d/nodes/BehaviorGraphData3D.hpp"
#include "haylen/3d/nodes/BehaviorPlayer3D.hpp"
#include "haylen/3d/nodes/BehaviorReference3D.hpp"
#include "haylen/3d/nodes/BehaviorValue3D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/math/Vec3.hpp"
#include "support/AllocationTracker.hpp"
#include "support/BehaviorGraphBuilder.hpp"
#include "support/RecordingBehaviorTarget.hpp"

namespace haylen::nodes3d {

// Runs behavior graphs on a target that keeps what they did. The nodes that `addMark` adds send one event each, so the order of the events is the order of the flows.
class BehaviorPlayer3DTest : public ::testing::Test {
  protected:
    using Type = BehaviorValue3D::Type;
    using Value = BehaviorValue3D;
    using Events = std::vector<std::size_t>;

    static constexpr std::string_view kSelectable = "KHR_node_selectability";
    static constexpr std::string_view kHoverable = "KHR_node_hoverability";

    // Gives the graph a variable and returns its index.
    std::size_t addVariable(const std::string& name, const Value& value) {
        builder.getData().variables.push_back({.name = name, .value = {.value = value}});
        return builder.getData().variables.size() - 1;
    }

    // Gives the graph an event that the app sends, with a node that hears it, and returns the node.
    std::size_t addReceiver(const std::string& id, std::vector<BehaviorGraphData3D::Socket> sockets = {}) {
        const std::size_t event = builder.getData().events.size();
        builder.getData().events.push_back({.id = id, .sockets = std::move(sockets)});
        const std::size_t node = builder.add("event/receive");
        builder.configure(node, "event", event);
        return node;
    }

    // Adds a node that sets a variable, whose value the caller gives.
    std::size_t addSetter(std::size_t variable) {
        const std::size_t node = builder.add("variable/set");
        builder.configure(node, "variables", core::Json::array({variable}));
        return node;
    }

    std::size_t addGetter(std::size_t variable) {
        const std::size_t node = builder.add("variable/get");
        builder.configure(node, "variable", variable);
        return node;
    }

    // Adds a node of a pointer operation with a value of the type.
    std::size_t addPointer(std::string_view operation, std::string_view pointer, Type type) {
        builder.getData().types.push_back(type);
        const std::size_t node = builder.add(operation);
        builder.configure(node, "pointer", pointer);
        builder.configure(node, "type", builder.getData().types.size() - 1);
        return node;
    }

    // Gives a node that moves a value its duration and a curve that is a straight line.
    void setMotion(std::size_t node, double duration) {
        builder.set(node, "duration", Value::fromFloat(duration));
        builder.set(node, "p1", Value::fromVec2({0.0F, 0.0F}));
        builder.set(node, "p2", Value::fromVec2({1.0F, 1.0F}));
    }

    // Declares the events of the selection and of the hover, whose sockets a file writes out.
    void declareTouches() {
        builder.declare("event/onSelect", kSelectable, {}, {{"selectedNode", Type::Ref}, {"controllerIndex", Type::Int}, {"selectionPoint", Type::Float3}, {"selectionRayOrigin", Type::Float3}, {"event", Type::Ref}});
        builder.declare("event/onHoverIn", kHoverable, {}, {{"hoveredNode", Type::Ref}, {"controllerIndex", Type::Int}, {"event", Type::Ref}});
        builder.declare("event/onHoverOut", kHoverable, {}, {{"hoveredNode", Type::Ref}, {"controllerIndex", Type::Int}, {"event", Type::Ref}});
    }

    [[nodiscard]] BehaviorPlayer3D play(const BehaviorPlayer3D::Options& options = {}) {
        return BehaviorPlayer3D(builder.compile(), target, options);
    }

    static void emit(BehaviorPlayer3D& player, std::string_view event, std::vector<Value> values = {}) {
        player.emit(player.getGraph().findEvent(event).value(), values);
    }

    test::BehaviorGraphBuilder builder;
    test::RecordingBehaviorTarget target;
};

TEST_F(BehaviorPlayer3DTest, StartsOnceAndTicksWithItsTimes) {
    const std::size_t start = builder.add("event/onStart");
    builder.flow(start, "out", builder.addMark());
    const std::size_t tick = builder.add("event/onTick");
    const std::size_t total = builder.addReport(tick, "timeSinceStart", Type::Float);
    const std::size_t step = builder.addReport(tick, "timeSinceLastTick", Type::Float);
    builder.flow(tick, "out", total);
    builder.flow(total, "out", step);
    BehaviorPlayer3D player = play();
    player.update(0.5);
    ASSERT_EQ(target.sent.size(), 3U);
    EXPECT_EQ(target.sent[0].event, 0U);
    EXPECT_EQ(target.sent[1].values.at(0).getFloat(), 0.0) << "The time of the graph starts with its first update.";
    EXPECT_TRUE(std::isnan(target.sent[2].values.at(0).getFloat()));

    target.sent.clear();
    player.update(0.25);
    ASSERT_EQ(target.sent.size(), 2U);
    EXPECT_EQ(target.sent[0].values.at(0).getFloat(), 0.25);
    EXPECT_EQ(target.sent[1].values.at(0).getFloat(), 0.25);
    EXPECT_EQ(player.getTime(), 0.25);
}

// The flows of a sequence run in the order of their names, each with everything that it activates.
TEST_F(BehaviorPlayer3DTest, RunsTheFlowsOfASequenceOneAfterTheOther) {
    const std::size_t start = builder.add("event/onStart");
    const std::size_t outer = builder.add("flow/sequence");
    const std::size_t inner = builder.add("flow/sequence");
    const std::size_t first = builder.addMark();
    const std::size_t second = builder.addMark();
    const std::size_t third = builder.addMark();
    builder.flow(start, "out", outer);
    builder.flow(outer, "b", third);
    builder.flow(outer, "a", inner);
    builder.flow(inner, "0", first);
    builder.flow(inner, "1", second);
    BehaviorPlayer3D player = play();
    player.update(0.0);
    EXPECT_EQ(target.takeEvents(), (Events{0, 1, 2}));
}

TEST_F(BehaviorPlayer3DTest, ChoosesAFlowByAConditionAndByANumber) {
    const std::size_t receiver = addReceiver("choose", {{.id = "open", .value = {.value = Value::fromBool(false)}}, {.id = "number", .value = {.value = Value::fromInt(0)}}});
    const std::size_t sequence = builder.add("flow/sequence");
    const std::size_t branch = builder.add("flow/branch");
    const std::size_t choice = builder.add("flow/switch");
    builder.flow(receiver, "out", sequence);
    builder.flow(sequence, "0", branch);
    builder.flow(sequence, "1", choice);
    builder.link(branch, "condition", receiver, "open");
    builder.flow(branch, "true", builder.addMark());
    builder.flow(branch, "false", builder.addMark());
    builder.configure(choice, "cases", core::Json::array({-4, 7}));
    builder.link(choice, "selection", receiver, "number");
    builder.flow(choice, "default", builder.addMark());
    builder.flow(choice, "-4", builder.addMark());
    builder.flow(choice, "7", builder.addMark());
    BehaviorPlayer3D player = play();
    emit(player, "choose", {Value::fromBool(true), Value::fromInt(7)});
    emit(player, "choose", {Value::fromBool(false), Value::fromInt(-4)});
    emit(player, "choose", {Value::fromBool(false), Value::fromInt(1)});
    player.update(0.0);
    EXPECT_EQ(target.takeEvents(), (Events{1, 5, 2, 4, 2, 3}));
}

// The condition of a loop reads the variable again before each round.
TEST_F(BehaviorPlayer3DTest, LoopsWhileAConditionHolds) {
    const std::size_t count = addVariable("count", Value::fromInt(0));
    const std::size_t start = builder.add("event/onStart");
    const std::size_t value = addGetter(count);
    const std::size_t more = builder.add("math/lt");
    builder.link(more, "a", value);
    builder.set(more, "b", Value::fromInt(3));
    const std::size_t next = builder.add("math/add");
    builder.link(next, "a", value);
    builder.set(next, "b", Value::fromInt(1));
    const std::size_t loop = builder.add("flow/while");
    builder.flow(start, "out", loop);
    builder.link(loop, "condition", more);
    const std::size_t setter = addSetter(count);
    builder.link(setter, "0", next);
    builder.flow(loop, "loopBody", setter);
    builder.flow(setter, "out", builder.addMark());
    builder.flow(loop, "completed", builder.addMark());
    BehaviorPlayer3D player = play();
    player.update(0.0);
    EXPECT_EQ(target.takeEvents(), (Events{0, 0, 0, 1}));
    EXPECT_EQ(player.getVariable(count).getInt(), 3);
}

TEST_F(BehaviorPlayer3DTest, CountsALoopFromItsStartToItsEnd) {
    const std::size_t start = builder.add("event/onStart");
    const std::size_t loop = builder.add("flow/for");
    builder.flow(start, "out", loop);
    builder.set(loop, "startIndex", Value::fromInt(2));
    builder.set(loop, "endIndex", Value::fromInt(5));
    builder.flow(loop, "loopBody", builder.addReport(loop, "index", Type::Int));
    builder.flow(loop, "completed", builder.addReport(loop, "index", Type::Int));
    BehaviorPlayer3D player = play();
    player.update(0.0);
    std::vector<std::int32_t> indices;
    for (const test::RecordingBehaviorTarget::Sent& sent : target.sent) {
        indices.push_back(sent.values.at(0).getInt());
    }

    EXPECT_EQ(indices, (std::vector<std::int32_t>{2, 3, 4, 5}));
    EXPECT_EQ(target.sent.back().event, 1U);
}

TEST_F(BehaviorPlayer3DTest, PassesAFlowACountOfTimesUntilItsReset) {
    const std::size_t receiver = addReceiver("go");
    const std::size_t again = addReceiver("reset");
    const std::size_t limit = builder.add("flow/doN");
    builder.set(limit, "n", Value::fromInt(2));
    builder.flow(receiver, "out", limit);
    builder.flow(again, "out", limit, "reset");
    builder.flow(limit, "out", builder.addReport(limit, "currentCount", Type::Int));
    BehaviorPlayer3D player = play();
    for (std::size_t round = 0; round < 3; ++round) {
        emit(player, "go");
    }

    player.update(0.0);
    ASSERT_EQ(target.sent.size(), 2U);
    EXPECT_EQ(target.sent[1].values.at(0).getInt(), 2);
    emit(player, "reset");
    emit(player, "go");
    player.update(0.1);
    ASSERT_EQ(target.sent.size(), 3U);
    EXPECT_EQ(target.sent[2].values.at(0).getInt(), 1);
}

TEST_F(BehaviorPlayer3DTest, OpensTheGatesOfAFlowInTurn) {
    const std::size_t receiver = addReceiver("go");
    const std::size_t again = addReceiver("reset");
    const std::size_t gate = builder.add("flow/multiGate");
    builder.configure(gate, "isRandom", false);
    builder.configure(gate, "isLoop", false);
    builder.flow(receiver, "out", gate);
    builder.flow(again, "out", gate, "reset");
    builder.flow(gate, "a", builder.addMark());
    builder.flow(gate, "b", builder.addMark());
    BehaviorPlayer3D player = play();
    for (std::size_t round = 0; round < 3; ++round) {
        emit(player, "go");
    }

    player.update(0.0);
    EXPECT_EQ(target.takeEvents(), (Events{2, 3})) << "A gate without a loop opens each flow once.";
    emit(player, "reset");
    emit(player, "go");
    player.update(0.1);
    EXPECT_EQ(target.takeEvents(), (Events{2}));
}

// A gate that picks at random still opens every flow once before it opens one again.
TEST_F(BehaviorPlayer3DTest, OpensEveryRandomGateOnceInARound) {
    constexpr std::size_t kGates = 70;
    const std::size_t receiver = addReceiver("go");
    const std::size_t gate = builder.add("flow/multiGate");
    builder.configure(gate, "isRandom", true);
    builder.configure(gate, "isLoop", true);
    builder.flow(receiver, "out", gate);
    for (std::size_t index = 0; index < kGates; ++index) {
        builder.flow(gate, std::to_string(index), builder.addMark());
    }

    BehaviorPlayer3D player = play();
    Events first;
    for (std::size_t round = 0; round < 2; ++round) {
        for (std::size_t index = 0; index < kGates; ++index) {
            emit(player, "go");
        }

        player.update(0.1);
        const Events events = target.takeEvents();
        std::vector<bool> opened(kGates + 1, false);
        for (const std::size_t event : events) {
            EXPECT_FALSE(opened.at(event)) << "The flow of the event " << event << " opened twice in the round " << round << ".";
            opened.at(event) = true;
        }

        ASSERT_EQ(events.size(), kGates);
        EXPECT_NE(events, first);
        first = events;
    }
}

TEST_F(BehaviorPlayer3DTest, WaitsForEveryInputFlow) {
    const std::size_t left = addReceiver("left");
    const std::size_t right = addReceiver("right");
    const std::size_t gather = builder.add("flow/waitAll");
    builder.configure(gather, "inputFlows", 2);
    builder.flow(left, "out", gather, "0");
    builder.flow(right, "out", gather, "1");
    builder.flow(gather, "out", builder.addReport(gather, "remainingInputs", Type::Int));
    builder.flow(gather, "completed", builder.addReport(gather, "remainingInputs", Type::Int));
    BehaviorPlayer3D player = play();
    emit(player, "left");
    emit(player, "left");
    emit(player, "right");
    player.update(0.0);
    ASSERT_EQ(target.sent.size(), 3U);
    EXPECT_EQ(target.sent[1].event, 2U);
    EXPECT_EQ(target.sent[1].values.at(0).getInt(), 1) << "The same flow counts once.";
    EXPECT_EQ(target.sent[2].event, 3U);
    EXPECT_EQ(target.sent[2].values.at(0).getInt(), 0);
}

TEST_F(BehaviorPlayer3DTest, ThrottlesAFlow) {
    const std::size_t tick = builder.add("event/onTick");
    const std::size_t throttle = builder.add("flow/throttle");
    builder.set(throttle, "duration", Value::fromFloat(0.25));
    builder.flow(tick, "out", throttle);
    builder.flow(throttle, "out", builder.addMark());
    builder.flow(throttle, "err", builder.addMark());
    BehaviorPlayer3D player = play();
    for (std::size_t frame = 0; frame < 5; ++frame) {
        player.update(0.125);
    }

    EXPECT_EQ(target.takeEvents(), (Events{0, 0, 0}));
}

TEST_F(BehaviorPlayer3DTest, RunsAFlowAfterADelay) {
    const std::size_t receiver = addReceiver("go");
    const std::size_t delay = builder.add("flow/setDelay");
    builder.set(delay, "duration", Value::fromFloat(0.5));
    builder.flow(receiver, "out", delay);
    builder.flow(delay, "out", builder.addMark());
    builder.flow(delay, "done", builder.addMark());
    BehaviorPlayer3D player = play();
    emit(player, "go");
    player.update(0.0);
    EXPECT_EQ(target.takeEvents(), (Events{1}));
    player.update(0.25);
    EXPECT_EQ(target.takeEvents(), Events{});
    player.update(0.25);
    EXPECT_EQ(target.takeEvents(), (Events{2}));
    player.update(1.0);
    EXPECT_EQ(target.takeEvents(), Events{});
}

TEST_F(BehaviorPlayer3DTest, CancelsTheDelayThatItNames) {
    const std::size_t receiver = addReceiver("go");
    const std::size_t cancel = addReceiver("cancel");
    const std::size_t delay = builder.add("flow/setDelay");
    builder.set(delay, "duration", Value::fromFloat(0.5));
    builder.flow(receiver, "out", delay);
    builder.flow(delay, "done", builder.addMark());
    const std::size_t canceller = builder.add("flow/cancelDelay");
    builder.link(canceller, "delay", delay, "lastDelay");
    builder.flow(cancel, "out", canceller);
    BehaviorPlayer3D player = play();
    emit(player, "go");
    emit(player, "go");
    emit(player, "cancel");
    player.update(0.0);
    player.update(1.0);
    EXPECT_EQ(target.takeEvents(), (Events{2})) << "Only the last delay ends.";
}

TEST_F(BehaviorPlayer3DTest, RefusesDelaysThatNothingCanWaitFor) {
    const std::size_t start = builder.add("event/onStart");
    const std::size_t loop = builder.add("flow/for");
    builder.set(loop, "startIndex", Value::fromInt(0));
    builder.set(loop, "endIndex", Value::fromInt(3));
    builder.flow(start, "out", loop);
    const std::size_t delay = builder.add("flow/setDelay");
    builder.set(delay, "duration", Value::fromFloat(1.0));
    builder.flow(loop, "loopBody", delay);
    builder.flow(delay, "out", builder.addMark());
    builder.flow(delay, "err", builder.addMark());
    const std::size_t negative = builder.add("flow/setDelay");
    builder.set(negative, "duration", Value::fromFloat(-1.0));
    builder.flow(loop, "completed", negative);
    builder.flow(negative, "err", builder.addMark());
    BehaviorPlayer3D player = play({.maxDelays = 2});
    player.update(0.0);
    EXPECT_EQ(target.takeEvents(), (Events{0, 0, 1, 2}));
}

// One node that sets several variables reads all its inputs before it sets the first.
TEST_F(BehaviorPlayer3DTest, SwapsTwoVariablesInOneNode) {
    const std::size_t left = addVariable("left", Value::fromFloat(1.0));
    const std::size_t right = addVariable("right", Value::fromFloat(2.0));
    const std::size_t start = builder.add("event/onStart");
    const std::size_t readsLeft = addGetter(left);
    const std::size_t readsRight = addGetter(right);
    const std::size_t swap = builder.add("variable/set");
    builder.configure(swap, "variables", core::Json::array({left, right}));
    builder.link(swap, std::to_string(left), readsRight);
    builder.link(swap, std::to_string(right), readsLeft);
    builder.flow(start, "out", swap);
    BehaviorPlayer3D player = play();
    player.update(0.0);
    EXPECT_EQ(player.getVariable(left).getFloat(), 2.0);
    EXPECT_EQ(player.getVariable(right).getFloat(), 1.0);
}

TEST_F(BehaviorPlayer3DTest, MovesAVariableToAValue) {
    const std::size_t place = addVariable("place", Value::fromFloat(2.0));
    const std::size_t start = builder.add("event/onStart");
    const std::size_t move = builder.add("variable/interpolate");
    builder.configure(move, "variable", place);
    builder.configure(move, "useSlerp", false);
    builder.set(move, "value", Value::fromFloat(6.0));
    setMotion(move, 2.0);
    builder.flow(start, "out", move);
    builder.flow(move, "out", builder.addMark());
    builder.flow(move, "done", builder.addMark());
    BehaviorPlayer3D player = play();
    player.update(0.0);
    EXPECT_EQ(target.takeEvents(), (Events{0}));
    EXPECT_EQ(player.getVariable(place).getFloat(), 2.0);
    player.update(1.0);
    EXPECT_NEAR(player.getVariable(place).getFloat(), 4.0, 1e-4);
    player.update(1.0);
    EXPECT_EQ(player.getVariable(place).getFloat(), 6.0);
    EXPECT_EQ(target.takeEvents(), (Events{1}));
}

// Setting a variable ends the motion that moves it, whose flow then never runs.
TEST_F(BehaviorPlayer3DTest, EndsTheMotionOfAVariableThatTheAppSets) {
    const std::size_t place = addVariable("place", Value::fromFloat(0.0));
    const std::size_t start = builder.add("event/onStart");
    const std::size_t move = builder.add("variable/interpolate");
    builder.configure(move, "variable", place);
    builder.configure(move, "useSlerp", false);
    builder.set(move, "value", Value::fromFloat(1.0));
    setMotion(move, 1.0);
    builder.flow(start, "out", move);
    builder.flow(move, "done", builder.addMark());
    BehaviorPlayer3D player = play();
    player.update(0.0);
    player.setVariable(place, Value::fromFloat(9.0));
    player.update(2.0);
    EXPECT_EQ(player.getVariable(place).getFloat(), 9.0);
    EXPECT_EQ(target.takeEvents(), Events{});
    EXPECT_THROW(player.setVariable(place, Value::fromInt(1)), std::invalid_argument);
    EXPECT_THROW(player.setVariable(5, Value::fromInt(1)), std::invalid_argument);
}

TEST_F(BehaviorPlayer3DTest, ReadsAndWritesThePropertiesThatPointersName) {
    target.properties = {{.pointer = "/nodes/2/translation", .value = Value::fromVec3({1.0F, 2.0F, 3.0F})}};
    const std::size_t receiver = addReceiver("go", {{.id = "node", .value = {.value = Value::fromInt(0)}}});
    const std::size_t get = addPointer("pointer/get", "/nodes/[index]/translation", Type::Float3);
    builder.link(get, "index", receiver, "node");
    const std::size_t valid = builder.addReport(get, "isValid", Type::Bool);
    const std::size_t value = builder.addReport(get, "value", Type::Float3);
    const std::size_t set = addPointer("pointer/set", "/nodes/[index]/translation", Type::Float3);
    builder.link(set, "index", receiver, "node");
    builder.set(set, "value", Value::fromVec3({7.0F, 8.0F, 9.0F}));
    builder.flow(receiver, "out", valid);
    builder.flow(valid, "out", value);
    builder.flow(value, "out", set);
    builder.flow(set, "out", builder.addMark());
    builder.flow(set, "err", builder.addMark());
    BehaviorPlayer3D player = play();
    emit(player, "go", {Value::fromInt(2)});
    emit(player, "go", {Value::fromInt(4)});
    emit(player, "go", {Value::fromInt(-1)});
    player.update(0.0);
    ASSERT_EQ(target.sent.size(), 9U);
    EXPECT_TRUE(target.sent[0].values.at(0).getBool());
    EXPECT_EQ(target.sent[1].values.at(0), Value::fromVec3({1.0F, 2.0F, 3.0F}));
    EXPECT_EQ(target.sent[2].event, 3U);
    EXPECT_EQ(target.properties[0].value, Value::fromVec3({7.0F, 8.0F, 9.0F}));
    EXPECT_FALSE(target.sent[3].values.at(0).getBool());
    EXPECT_EQ(target.sent[5].event, 4U);
    EXPECT_EQ(target.sent[8].event, 4U);
}

TEST_F(BehaviorPlayer3DTest, WritesNoPropertyThatIsOnlyRead) {
    target.properties = {{.pointer = "/nodes.length", .value = Value::fromInt(3), .writable = false}};
    const std::size_t start = builder.add("event/onStart");
    const std::size_t set = addPointer("pointer/set", "/nodes.length", Type::Int);
    builder.set(set, "value", Value::fromInt(9));
    builder.flow(start, "out", set);
    builder.flow(set, "out", builder.addMark());
    builder.flow(set, "err", builder.addMark());
    BehaviorPlayer3D player = play();
    player.update(0.0);
    EXPECT_EQ(target.takeEvents(), (Events{1}));
    EXPECT_EQ(target.properties[0].value.getInt(), 3);
}

// A rotation turns along the shorter arc, on which its half is the unit quaternion between both.
TEST_F(BehaviorPlayer3DTest, TurnsAPropertyThatIsARotation) {
    target.properties = {{.pointer = "/nodes/0/rotation", .value = Value::fromVec4({0.0F, 0.0F, 0.0F, 1.0F}), .rotation = true}};
    const std::size_t start = builder.add("event/onStart");
    const std::size_t move = addPointer("pointer/interpolate", "/nodes/0/rotation", Type::Float4);
    builder.set(move, "value", Value::fromVec4({0.0F, 1.0F, 0.0F, 0.0F}));
    setMotion(move, 1.0);
    builder.flow(start, "out", move);
    builder.flow(move, "done", builder.addMark());
    BehaviorPlayer3D player = play();
    player.update(0.0);
    player.update(0.5);
    const Value half = target.properties[0].value;
    EXPECT_NEAR(half.numbers[1], std::sqrt(0.5), 1e-4);
    EXPECT_NEAR(half.numbers[3], std::sqrt(0.5), 1e-4);
    player.update(0.5);
    EXPECT_EQ(target.properties[0].value, Value::fromVec4({0.0F, 1.0F, 0.0F, 0.0F}));
    EXPECT_EQ(target.takeEvents(), (Events{0}));
}

// An animation of two seconds plays from its first second to its fifth, so it starts over at the end of each pass.
TEST_F(BehaviorPlayer3DTest, PlaysAnAnimationThatRepeatsOnItsTimeline) {
    target.animations = {{.start = 0.0, .end = 2.0}};
    const std::size_t start = builder.add("event/onStart");
    const std::size_t playback = builder.add("animation/start");
    builder.refer(playback, "animation", "/animations/0");
    builder.set(playback, "startTime", Value::fromFloat(1.0));
    builder.set(playback, "endTime", Value::fromFloat(5.0));
    builder.set(playback, "speed", Value::fromFloat(2.0));
    builder.flow(start, "out", playback);
    builder.flow(playback, "out", builder.addMark());
    builder.flow(playback, "done", builder.addMark());
    target.properties = {{.pointer = "/animations/0", .value = Value::fromReference({.kind = BehaviorReference3D::Kind::Animation, .id = 0}), .writable = false}};
    BehaviorPlayer3D player = play();
    player.update(0.0);
    EXPECT_EQ(target.takeEvents(), (Events{0}));
    target.applied.clear();
    player.update(0.25);
    player.update(0.5);
    player.update(0.5);
    player.update(1.0);
    player.update(1.0);
    const std::vector<std::pair<std::size_t, double>> expected{{0, 1.5}, {0, 0.5}, {0, 1.5}, {0, 1.0}};
    EXPECT_EQ(target.applied, expected) << "The animation ends at its fifth second, which is the first of its third pass.";
    EXPECT_EQ(target.takeEvents(), (Events{1}));
}

// A speed near the largest number carries the time of an endless animation past every number, so the animation ends at its start.
TEST_F(BehaviorPlayer3DTest, EndsAnAnimationWhoseTimeOverflows) {
    target.animations = {{.start = 0.0, .end = 2.0}};
    const std::size_t start = builder.add("event/onStart");
    const std::size_t playback = builder.add("animation/start");
    builder.refer(playback, "animation", "/animations/0");
    builder.set(playback, "startTime", Value::fromFloat(0.5));
    builder.set(playback, "endTime", Value::fromFloat(std::numeric_limits<double>::infinity()));
    builder.set(playback, "speed", Value::fromFloat(1e308));
    builder.flow(start, "out", playback);
    builder.flow(playback, "done", builder.addMark());
    target.properties = {{.pointer = "/animations/0", .value = Value::fromReference({.kind = BehaviorReference3D::Kind::Animation, .id = 0}), .writable = false}};
    BehaviorPlayer3D player = play();
    player.update(0.0);
    player.update(4.0);
    EXPECT_EQ(target.takeEvents(), (Events{0}));
    ASSERT_FALSE(target.applied.empty());
    EXPECT_DOUBLE_EQ(target.applied.back().second, 0.5);

    target.applied.clear();
    player.update(1.0);
    EXPECT_TRUE(target.applied.empty());
}

TEST_F(BehaviorPlayer3DTest, StopsAnAnimationNowOrAtATime) {
    target.animations = {{.start = 0.0, .end = 4.0}, {.start = 0.0, .end = 4.0}};
    const BehaviorReference3D first{.kind = BehaviorReference3D::Kind::Animation, .id = 0};
    const BehaviorReference3D second{.kind = BehaviorReference3D::Kind::Animation, .id = 1};
    BehaviorPlayer3D player = play();
    player.update(0.0);
    ASSERT_TRUE(player.startAnimation(first, 0.0, std::numeric_limits<double>::infinity(), 1.0, {}));
    ASSERT_TRUE(player.startAnimation(second, 4.0, 0.0, 1.0, {}));
    ASSERT_TRUE(player.stopAnimationAt(second, 2.5, {}));
    player.update(1.0);
    ASSERT_TRUE(player.stopAnimation(first));
    player.update(1.0);
    player.update(1.0);
    const std::vector<std::pair<std::size_t, double>> expected{{0, 1.0}, {1, 3.0}, {1, 2.5}};
    EXPECT_EQ(target.applied, expected);

    EXPECT_FALSE(player.startAnimation(first, 0.0, 1.0, 0.0, {})) << "A speed of 0 never ends.";
    EXPECT_FALSE(player.startAnimation(first, std::numeric_limits<double>::quiet_NaN(), 1.0, 1.0, {}));
    EXPECT_FALSE(player.stopAnimation({.kind = BehaviorReference3D::Kind::Animation, .id = 2}));
    EXPECT_FALSE(player.stopAnimation({.kind = BehaviorReference3D::Kind::Node, .id = 0}));
}

TEST_F(BehaviorPlayer3DTest, TellsTheStateOfItsAnimations) {
    target.animations = {{.start = 0.5, .end = 2.0}};
    BehaviorPlayer3D player = play();
    player.update(0.0);
    ASSERT_TRUE(player.startAnimation({.kind = BehaviorReference3D::Kind::Animation, .id = 0}, 0.0, 10.0, 1.0, {}));
    player.update(3.0);
    // clang-format off
    const auto read = [&player](std::string_view name) {
        const std::optional<BehaviorTarget3D::Property> property = player.findProperty("/animations/0/extensions/KHR_interactivity/" + std::string(name));
        return property ? player.getProperty(*property) : Value::getDefault(Type::Ref);
    };
    // clang-format on
    EXPECT_EQ(read("isPlaying"), Value::fromBool(true));
    EXPECT_EQ(read("minTime"), Value::fromFloat(0.5));
    EXPECT_EQ(read("maxTime"), Value::fromFloat(2.0));
    EXPECT_EQ(read("playhead"), Value::fromFloat(1.0));
    EXPECT_EQ(read("virtualPlayhead"), Value::fromFloat(3.0));
    EXPECT_FALSE(player.findProperty("/animations/1/extensions/KHR_interactivity/isPlaying").has_value());
    EXPECT_FALSE(player.findProperty("/animations/00/extensions/KHR_interactivity/isPlaying").has_value());
    EXPECT_FALSE(player.findProperty("/animations/0/extensions/KHR_interactivity/speed").has_value());
    const std::optional<BehaviorTarget3D::Property> limit = player.findProperty("/extensions/KHR_interactivity/limits/maxActiveDelays");
    ASSERT_TRUE(limit.has_value());
    EXPECT_EQ(player.getProperty(*limit), Value::fromInt(4096));
}

// An event that a graph sends reaches the app at once and the graph itself in the next update.
TEST_F(BehaviorPlayer3DTest, HearsItsOwnEventsInTheNextUpdate) {
    const std::size_t receiver = addReceiver("ping");
    const std::size_t send = builder.add("event/send");
    builder.configure(send, "event", 0);
    builder.flow(receiver, "out", send);
    BehaviorPlayer3D player = play();
    emit(player, "ping");
    player.update(0.0);
    EXPECT_EQ(target.takeEvents(), (Events{0}));
    player.update(0.0);
    EXPECT_EQ(target.takeEvents(), (Events{0}));
}

TEST_F(BehaviorPlayer3DTest, TakesOnlyTheValuesOfAnEvent) {
    const std::size_t receiver = addReceiver("open", {{.id = "speed", .value = {.value = Value::fromFloat(1.5)}}});
    builder.flow(receiver, "out", builder.addReport(receiver, "speed", Type::Float));
    BehaviorPlayer3D player = play();
    ASSERT_EQ(player.getEventValues(0).size(), 1U);
    EXPECT_EQ(player.getEventValues(0)[0].getFloat(), 1.5);
    EXPECT_THROW(emit(player, "open"), std::invalid_argument);
    EXPECT_THROW(emit(player, "open", {Value::fromInt(1)}), std::invalid_argument);
    EXPECT_THROW(player.emit(9, {}), std::invalid_argument);
    emit(player, "open", {Value::fromFloat(4.0)});
    player.update(0.0);
    ASSERT_EQ(target.sent.size(), 1U);
    EXPECT_EQ(target.sent[0].values.at(0).getFloat(), 4.0);
}

TEST_F(BehaviorPlayer3DTest, HearsAPressFromTheNodeUpToItsRoot) {
    declareTouches();
    target.parents = {std::nullopt, 0, 1, 0};
    const std::array<std::size_t, 3> heard{0, 2, 3};
    std::array<std::size_t, 3> receivers{};
    for (std::size_t index = 0; index < heard.size(); ++index) {
        receivers[index] = builder.add("event/onSelect", kSelectable);
        builder.configure(receivers[index], "nodeIndex", heard[index]);
    }

    for (const std::size_t receiver : receivers) {
        const std::size_t report = builder.addReport(receiver, "selectedNode", Type::Ref);
        builder.flow(receiver, "out", report);
        builder.flow(report, "out", builder.addReport(receiver, "selectionPoint", Type::Float3));
    }

    BehaviorPlayer3D player = play();
    player.select({.node = 2, .point = math::Vec3(1.0F, 2.0F, 3.0F)});
    player.update(0.0);
    ASSERT_EQ(target.sent.size(), 4U);
    EXPECT_EQ(target.sent[0].event, 2U);
    EXPECT_EQ(target.sent[0].values.at(0), Value::fromReference({.kind = BehaviorReference3D::Kind::Node, .id = 2}));
    EXPECT_EQ(target.sent[1].values.at(0), Value::fromVec3({1.0F, 2.0F, 3.0F}));
    EXPECT_EQ(target.sent[2].event, 0U);
    EXPECT_EQ(target.sent[2].values.at(0), Value::fromReference({.kind = BehaviorReference3D::Kind::Node, .id = 2})) << "Every node hears which one the person pressed.";
    EXPECT_THROW(player.select({.node = 4}), std::invalid_argument);
}

// An operation of an extension that its file declares with other sockets is not the one that the engine knows, so its nodes do nothing.
TEST_F(BehaviorPlayer3DTest, LeavesOutAnOperationWithOtherSockets) {
    target.parents = {std::nullopt};
    builder.declare("event/onSelect", kSelectable, {}, {{"selectedNode", Type::Ref}, {"pressure", Type::Float}});
    const std::size_t receiver = builder.add("event/onSelect", kSelectable);
    builder.configure(receiver, "nodeIndex", 0);
    builder.flow(receiver, "out", builder.addMark());
    BehaviorPlayer3D player = play();
    player.select({.node = 0});
    player.update(0.0);
    EXPECT_EQ(target.takeEvents(), Events{});
}

TEST_F(BehaviorPlayer3DTest, KeepsAPressFromTheNodesAbove) {
    declareTouches();
    target.parents = {std::nullopt, 0};
    const std::size_t root = builder.add("event/onSelect", kSelectable);
    builder.configure(root, "nodeIndex", 0);
    const std::size_t child = builder.add("event/onSelect", kSelectable);
    builder.configure(child, "nodeIndex", 1);
    const std::size_t stop = builder.add("event/stopPropagation");
    builder.set(stop, "stopImmediate", Value::fromBool(false));
    builder.link(stop, "event", child, "event");
    builder.flow(root, "out", builder.addMark());
    builder.flow(child, "out", stop);
    builder.flow(stop, "out", builder.addMark());
    BehaviorPlayer3D player = play();
    player.select({.node = 1});
    player.update(0.0);
    EXPECT_EQ(target.takeEvents(), (Events{1}));
    player.select({.node = 0});
    player.update(0.0);
    EXPECT_EQ(target.takeEvents(), (Events{0}));
}

// A pointer that goes from one child to another never leaves the node that holds both.
TEST_F(BehaviorPlayer3DTest, HearsAPointerThatEntersAndLeavesNodes) {
    declareTouches();
    target.parents = {std::nullopt, 0, 0};
    std::vector<std::size_t> receivers;
    for (std::size_t node = 0; node < 3; ++node) {
        for (const std::string_view operation : {"event/onHoverIn", "event/onHoverOut"}) {
            receivers.push_back(builder.add(operation, kHoverable));
            builder.configure(receivers.back(), "nodeIndex", node);
        }
    }

    for (const std::size_t receiver : receivers) {
        builder.flow(receiver, "out", builder.addMark());
    }

    BehaviorPlayer3D player = play();
    player.hover(0, 1);
    player.update(0.0);
    EXPECT_EQ(target.takeEvents(), (Events{2, 0}));
    player.hover(0, 1);
    player.hover(0, 2);
    player.update(0.0);
    EXPECT_EQ(target.takeEvents(), (Events{3, 4}));
    player.hover(1, 0);
    player.hover(0, std::nullopt);
    player.update(0.0);
    EXPECT_EQ(target.takeEvents(), (Events{0, 5, 1})) << "Each pointer hovers on its own.";
}

TEST_F(BehaviorPlayer3DTest, WritesMessagesWithTheirValues) {
    const std::size_t start = builder.add("event/onStart");
    const std::size_t pi = builder.add("math/Pi");
    const std::size_t log = builder.add("debug/log");
    builder.configure(log, "severity", 1);
    builder.configure(log, "message", "Turned by {angle} and {{kept}}.");
    builder.link(log, "angle", pi);
    builder.flow(start, "out", log);
    BehaviorPlayer3D player = play();
    player.update(0.0);
    ASSERT_EQ(target.messages.size(), 1U);
    EXPECT_EQ(target.messages[0].first, 1);
    EXPECT_EQ(target.messages[0].second, "Turned by 3.141592653589793 and {kept}.");
}

// A file names the length of its message, so a loop that writes a huge one stops by its length and not by its rounds.
TEST_F(BehaviorPlayer3DTest, CountsTheLengthOfAMessageInItsLimit) {
    const std::size_t start = builder.add("event/onStart");
    const std::size_t loop = builder.add("flow/while");
    builder.set(loop, "condition", Value::fromBool(true));
    builder.flow(start, "out", loop);
    const std::size_t log = builder.add("debug/log");
    builder.configure(log, "severity", 1);
    builder.configure(log, "message", std::string(65536, 'a'));
    builder.flow(loop, "loopBody", log);
    BehaviorPlayer3D player = play({.maxOperations = 1000});
    player.update(0.0);
    EXPECT_FALSE(player.getProblem().empty());
    EXPECT_LT(target.messages.size(), 5U);
}

TEST_F(BehaviorPlayer3DTest, StopsAGraphThatNeverEnds) {
    const std::size_t start = builder.add("event/onStart");
    const std::size_t loop = builder.add("flow/while");
    builder.set(loop, "condition", Value::fromBool(true));
    builder.flow(start, "out", loop);
    const std::size_t tick = builder.add("event/onTick");
    builder.flow(tick, "out", builder.addMark());
    BehaviorPlayer3D player = play({.maxOperations = 100});
    player.update(0.0);
    EXPECT_EQ(player.getProblem(), "The behavior graph ran 100 operations in one update without an end and stopped at the node 1, \"flow/while\". Check the loop that leads to that node.");
    player.update(0.1);
    EXPECT_EQ(target.takeEvents(), Events{});
    EXPECT_THROW(static_cast<void>(play({.maxOperations = 0})), std::invalid_argument);
}

// An app that goes on sending to a graph that takes no update hears of it, and the graph runs on with the events that wait.
TEST_F(BehaviorPlayer3DTest, RefusesTheEventsPastItsQueueAndRunsOn) {
    const std::size_t receiver = addReceiver("go");
    builder.flow(receiver, "out", builder.addMark());
    BehaviorPlayer3D player = play();
    for (std::size_t sent = 0; sent < BehaviorPlayer3D::kMaxWaiting; ++sent) {
        emit(player, "go");
    }

    EXPECT_THROW(emit(player, "go"), std::logic_error);
    player.update(0.0);
    EXPECT_EQ(player.getProblem(), "");
    EXPECT_EQ(target.takeEvents().size(), BehaviorPlayer3D::kMaxWaiting);

    // The graph hears the events that it sent itself in the update after.
    player.update(0.1);
    emit(player, "go");
    player.update(0.1);
    EXPECT_EQ(target.takeEvents().size(), 1U);
}

// A graph that waits for the app moves nothing by itself, so an app that draws only what changes rests while it waits.
TEST_F(BehaviorPlayer3DTest, RestsWhileItWaitsForTheApp) {
    const std::size_t receiver = addReceiver("go");
    const std::size_t delay = builder.add("flow/setDelay");
    builder.set(delay, "duration", Value::fromFloat(0.5));
    builder.flow(receiver, "out", delay);
    BehaviorPlayer3D player = play();
    EXPECT_TRUE(player.isMoving()) << "The start of the graph waits for its first update.";
    player.update(0.0);
    EXPECT_FALSE(player.isMoving());
    emit(player, "go");
    EXPECT_TRUE(player.isMoving());
    player.update(0.1);
    EXPECT_TRUE(player.isMoving()) << "The delay still runs.";
    player.update(0.5);
    EXPECT_FALSE(player.isMoving());
}

// Two placed copies of one model run the same graph with variables of their own.
TEST_F(BehaviorPlayer3DTest, SharesAGraphBetweenPlayers) {
    const std::size_t score = addVariable("score", Value::fromInt(1));
    const std::shared_ptr<const BehaviorGraph3D> graph = builder.compile();
    BehaviorPlayer3D first(graph, target);
    BehaviorPlayer3D second(graph, target);
    first.setVariable(score, Value::fromInt(5));
    EXPECT_EQ(first.getVariable(score).getInt(), 5);
    EXPECT_EQ(second.getVariable(score).getInt(), 1);
}

TEST_F(BehaviorPlayer3DTest, UpdatesWithoutAllocating) {
    target.keepsEvents = false;
    target.properties = {{.pointer = "/nodes/0/translation", .value = Value::fromVec3({})}};
    const std::size_t place = addVariable("place", Value::fromFloat(0.0));
    const std::size_t tick = builder.add("event/onTick");
    const std::size_t scaled = builder.add("math/mul");
    builder.link(scaled, "a", tick, "timeSinceStart");
    builder.set(scaled, "b", Value::fromFloat(2.0));
    const std::size_t vector = builder.add("math/combine3");
    builder.link(vector, "a", scaled);
    builder.set(vector, "b", Value::fromFloat(0.0));
    builder.set(vector, "c", Value::fromFloat(0.0));
    const std::size_t set = addPointer("pointer/set", "/nodes/0/translation", Type::Float3);
    builder.link(set, "value", vector);
    const std::size_t setter = addSetter(place);
    builder.link(setter, std::to_string(place), scaled);
    const std::size_t delay = builder.add("flow/setDelay");
    builder.set(delay, "duration", Value::fromFloat(0.05));
    builder.flow(tick, "out", set);
    builder.flow(set, "out", setter);
    builder.flow(setter, "out", delay);
    builder.flow(delay, "done", builder.addMark());
    BehaviorPlayer3D player = play();
    for (std::size_t frame = 0; frame < 30; ++frame) {
        player.update(1.0 / 60.0);
    }

    std::size_t allocations = 0;
    {
        const test::AllocationTracker tracker;
        for (std::size_t frame = 0; frame < 30; ++frame) {
            player.update(1.0 / 60.0);
        }

        allocations = tracker.getAllocations();
    }

    EXPECT_EQ(allocations, 0U);
    EXPECT_NEAR(target.properties[0].value.numbers[0], player.getTime() * 2.0, 1e-9);
}

} // namespace haylen::nodes3d
