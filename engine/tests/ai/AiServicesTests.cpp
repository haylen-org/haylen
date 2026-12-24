#include <gtest/gtest.h>

#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "haylen/ai/BehaviorNodeProvider.hpp"
#include "haylen/ai/BehaviorNodesClient.hpp"
#include "haylen/ai/BehaviorTreesClient.hpp"
#include "haylen/ai/CurveShapeProvider.hpp"
#include "haylen/ai/CurveShapesClient.hpp"
#include "haylen/ai/InfluenceMapsClient.hpp"
#include "haylen/ai/MachineStateProvider.hpp"
#include "haylen/ai/PerceptionChange.hpp"
#include "haylen/ai/PerceptionsClient.hpp"
#include "haylen/ai/StateMachinesClient.hpp"
#include "haylen/ai/UtilitySelectorsClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Variant.hpp"
#include "support/EngineFixture.hpp"
#include "support/Owners.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::ai {

// Plugins of every language keep behavior trees, state machines, utility selectors, influence maps and the perceptions of their agents by their handles through the services of `haylen.ai`, and add the kinds of behavior nodes and the shapes of response curves that they all reach.
class AiServicesTest : public ::testing::Test {
  protected:
    // A kind of behavior node that runs for the ticks of its options, counting them in its memory, then writes `done` into the blackboard and answers what its first child answers.
    class Countdown final : public BehaviorNodeProvider {
      public:
        explicit Countdown(BehaviorTreesClient service) noexcept : trees(service) {}

        [[nodiscard]] std::uint32_t getMemorySize() override {
            return sizeof(std::uint32_t);
        }

        [[nodiscard]] BehaviorStatus tick(const BehaviorNodeClient::Step& step) override {
            const varn::dataview::DataView view = varn::dataview::DataView::share(step.memory);
            auto* ticked = reinterpret_cast<std::uint32_t*>(view.data());
            const core::Variant* ticks = step.options.find("ticks");
            if (++*ticked < static_cast<std::uint32_t>(ticks->getInteger())) {
                return BehaviorStatus::Running;
            }

            trees.setNodeValue(step.node, "done", core::Variant::fromBool(true));
            return trees.tickChild(step.node, 0, step.deltaSeconds);
        }

      private:
        BehaviorTreesClient trees;
    };

    // A shape of response curves that steps from a tenth to the whole utility at the middle of the input.
    class Step final : public CurveShapeProvider {
      public:
        [[nodiscard]] float evaluate(float input, const CurveShapeClient::Curve&) override {
            return input >= 0.5F ? 1.0F : 0.1F;
        }
    };

    // A state that asks for the state "idle" and releases its machine as it enters, as the last state of an enemy that dies does.
    class Dying final : public MachineStateProvider {
      public:
        explicit Dying(StateMachinesClient service) noexcept : machines(service) {}

        void enter() override {
            machines.change(machine, "idle");
            machines.release(machine);
        }

        void update(float) override {}
        void exit() override {}

        HaylenHandle machine = 0;

      private:
        StateMachinesClient machines;
    };

    // A state that records when the machine enters, updates and exits it, such as "+idle", "idle" and "-idle".
    class Recorder final : public MachineStateProvider {
      public:
        Recorder(std::string state, std::string& journal) : name(std::move(state)), log(journal) {}

        void enter() override {
            log += "+" + name + " ";
        }

        void update(float) override {
            log += name + " ";
        }

        void exit() override {
            log += "-" + name + " ";
        }

      private:
        std::string name;
        std::string& log;
    };

    void SetUp() override {
        fixture.frames(1);
        maps = fixture.engine().getClient<InfluenceMapsClient>();
        perceptions = fixture.engine().getClient<PerceptionsClient>();
        lifetimes = fixture.engine().getClient<core::LifetimesClient>();
    }

    // The changes that an update writes, each with its target, such as "perceived 7".
    [[nodiscard]] std::string changesAfter(HaylenHandle perception, float seconds) const {
        std::string changes;
        perceptions.update(perception, seconds, HaylenSink{.write = &AiServicesTest::collectEvent, .user = &changes});
        return changes;
    }

    // The targets that a perception remembers, each marked with "*" while it is sensed.
    [[nodiscard]] std::string recordsOf(HaylenHandle perception) const {
        std::string records;
        perceptions.getRecords(perception, HaylenSink{.write = &AiServicesTest::collectRecord, .user = &records});
        return records;
    }

    // The places along x that a perception remembers its targets at.
    [[nodiscard]] std::vector<float> placesOf(HaylenHandle perception) const {
        std::vector<float> places;
        perceptions.getRecords(perception, HaylenSink{.write = &AiServicesTest::collectPlace, .user = &places});
        return places;
    }

    // The result that a call fails with, or `HAYLEN_RESULT_OK` for a call that worked.
    [[nodiscard]] static HaylenResult resultOf(const std::function<void()>& call) {
        try {
            call();
        } catch (const core::ContractError& error) {
            return error.getResult();
        }

        return HAYLEN_RESULT_OK;
    }

    static void collectEvent(void* user, const void* item) {
        const PerceptionsClient::Event event = PerceptionsClient::Event::fromC(*static_cast<const HaylenAiPerceptionsEvent*>(item));
        auto& changes = *static_cast<std::string*>(user);
        changes += (changes.empty() ? "" : ",") + std::string(core::EnumNames<PerceptionChange>::name(event.change)) + " " + std::to_string(event.record.target);
    }

    static void collectRecord(void* user, const void* item) {
        const PerceptionsClient::Record record = PerceptionsClient::Record::fromC(*static_cast<const HaylenAiPerceptionsRecord*>(item));
        auto& records = *static_cast<std::string*>(user);
        records += (records.empty() ? "" : ",") + std::to_string(record.target) + (record.sensed ? "*" : "");
    }

    static void collectPlace(void* user, const void* item) {
        const PerceptionsClient::Record record = PerceptionsClient::Record::fromC(*static_cast<const HaylenAiPerceptionsRecord*>(item));
        static_cast<std::vector<float>*>(user)->push_back(record.position.x);
    }

    // The description of a node, such as the map of a sequence with its children.
    [[nodiscard]] static core::Variant describe(std::string kind, std::vector<std::pair<std::string, core::Variant>> fields) {
        fields.emplace_back("kind", core::Variant::fromString(std::move(kind)));
        return core::Variant::fromMap(std::move(fields));
    }

    test::EngineFixture fixture;
    InfluenceMapsClient maps;
    PerceptionsClient perceptions;
    core::LifetimesClient lifetimes;
};

TEST_F(AiServicesTest, AnInfluenceMapStampsSpreadsAndFindsItsSpots) {
    const HaylenHandle map = maps.create(0, {.columns = 8, .rows = 8, .cellSize = 2.0F, .origin = {}, .next = nullptr});
    maps.stamp(map, {5.0F, 5.0F}, 1.0F, 1.0F, Falloff::Constant);
    EXPECT_FLOAT_EQ(maps.getCell(map, 2, 2), 1.0F);
    EXPECT_FLOAT_EQ(maps.sample(map, {5.0F, 5.0F}), 1.0F);

    maps.propagate(map, 0.5F, 0.0F);
    EXPECT_GT(maps.getCell(map, 3, 2), 0.0F);
    EXPECT_LT(maps.getCell(map, 3, 2), 1.0F);

    maps.setCell(map, 6, 6, 4.0F);
    const InfluenceMapsClient::Spot highest = maps.findHighest(map, {8.0F, 8.0F}, 100.0F);
    ASSERT_TRUE(highest.found);
    EXPECT_FLOAT_EQ(highest.value, 4.0F);
    EXPECT_FLOAT_EQ(highest.position.x, 13.0F);
    maps.fill(map, -1.0F);
    maps.scale(map, 2.0F);
    EXPECT_FLOAT_EQ(maps.findLowest(map, {8.0F, 8.0F}, 2.0F).value, -2.0F);
    EXPECT_FALSE(maps.findHighest(map, {-100.0F, -100.0F}, 1.0F).found);

    // The danger is taken from what the map holds, and only a map of the same size fits.
    const HaylenHandle danger = maps.create(0, {.columns = 8, .rows = 8, .cellSize = 2.0F, .origin = {}, .next = nullptr});
    maps.setCell(danger, 1, 1, 3.0F);
    maps.addMap(map, danger, -0.5F);
    EXPECT_FLOAT_EQ(maps.getCell(map, 1, 1), -3.5F);
    EXPECT_FLOAT_EQ(maps.getCell(map, 1, 2), -2.0F);
    const HaylenHandle small = maps.create(0, {.columns = 4, .rows = 8, .cellSize = 2.0F, .origin = {}, .next = nullptr});
    EXPECT_EQ(resultOf([&] { maps.addMap(map, small, 1.0F); }), HAYLEN_RESULT_INVALID);

    EXPECT_EQ(resultOf([&] { static_cast<void>(maps.getCell(map, 8, 0)); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(resultOf([&] { static_cast<void>(maps.create(0, {.columns = 0, .rows = 4, .cellSize = 1.0F, .origin = {}, .next = nullptr})); }), HAYLEN_RESULT_INVALID);
    maps.release(map);
    EXPECT_EQ(resultOf([&] { static_cast<void>(maps.sample(map, {})); }), HAYLEN_RESULT_STALE);
}

TEST_F(AiServicesTest, APerceptionPerceivesLosesAndForgetsItsTargets) {
    const HaylenHandle perception = perceptions.create(0, {.forgetAfter = 1.0F, .maxRecords = 8, .next = nullptr});
    perceptions.report(perception, {.target = 7, .sense = Sense::Sight, .team = 2, .position = {1.0F, 0.0F, 0.0F}, .strength = 1.0F, .next = nullptr});
    perceptions.report(perception, {.target = 9, .sense = Sense::Hearing, .team = 4, .position = {}, .strength = 0.5F, .next = nullptr});
    EXPECT_EQ(changesAfter(perception, 0.1F), "perceived 7,perceived 9");
    EXPECT_EQ(recordsOf(perception), "7*,9");

    EXPECT_EQ(changesAfter(perception, 0.1F), "lost 7");

    // The records move with an origin 100 meters to the right, as every body of the world does.
    perceptions.shiftOrigin(perception, {100.0, 0.0, 0.0});
    EXPECT_EQ(placesOf(perception), (std::vector<float>{-99.0F, -100.0F}));
    EXPECT_TRUE(perceptions.forget(perception, 9));
    EXPECT_FALSE(perceptions.forget(perception, 9));
    EXPECT_EQ(changesAfter(perception, 1.0F), "forgotten 9,forgotten 7");
    EXPECT_EQ(recordsOf(perception), "");

    EXPECT_EQ(resultOf([&] { perceptions.report(perception, {.target = 1, .sense = Sense::Touch, .team = 0, .position = {}, .strength = 2.0F, .next = nullptr}); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(resultOf([&] { static_cast<void>(changesAfter(perception, -1.0F)); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(resultOf([&] { static_cast<void>(perceptions.create(0, {.forgetAfter = 1.0F, .maxRecords = 0, .next = nullptr})); }), HAYLEN_RESULT_INVALID);
}

TEST_F(AiServicesTest, MapsAndPerceptionsEndWithTheirOwner) {
    const HaylenOwner owner = lifetimes.create({});
    const HaylenHandle map = maps.create(owner, {.columns = 2, .rows = 2, .cellSize = 1.0F, .origin = {}, .next = nullptr});
    const HaylenHandle perception = perceptions.create(owner, {.forgetAfter = 1.0F, .maxRecords = 4, .next = nullptr});
    lifetimes.end(owner);

    EXPECT_EQ(resultOf([&] { maps.fill(map, 1.0F); }), HAYLEN_RESULT_STALE);
    EXPECT_EQ(resultOf([&] { static_cast<void>(recordsOf(perception)); }), HAYLEN_RESULT_STALE);
}

// A node of a plugin keeps its progress in the memory that the tree holds for it, ticks its children and shares the blackboard through the key of its step, and a tree that ticks it after its kind left fails.
TEST_F(AiServicesTest, ATreeTicksTheNodesThatAPluginAddsWithTheirMemoryChildrenAndBlackboard) {
    const BehaviorTreesClient trees = fixture.engine().getClient<BehaviorTreesClient>();
    const BehaviorNodesClient nodes = fixture.engine().getClient<BehaviorNodesClient>();
    Countdown countdown(trees);
    const HaylenHandle kind = nodes.add("test.countdown", countdown.getClient(), test::Owners::make(fixture.engine()));

    const core::Variant wait = describe("wait", {{"seconds", core::Variant::fromNumber(0.0)}});
    const core::Variant node = describe("test.countdown", {{"options", core::Variant::fromMap({{"ticks", core::Variant::fromInteger(3)}})}, {"children", core::Variant::fromList({wait})}});
    const core::Variant root = describe("sequence", {{"children", core::Variant::fromList({node})}});
    const HaylenHandle tree = trees.create(0, {.description = root, .blackboard = core::Variant::fromMap({{"done", core::Variant::fromBool(false)}}), .next = nullptr});

    EXPECT_EQ(trees.tick(tree, 0.1F), BehaviorStatus::Running);
    EXPECT_EQ(trees.tick(tree, 0.1F), BehaviorStatus::Running);
    EXPECT_FALSE(trees.getValue(tree, "done").getBool());
    EXPECT_EQ(trees.tick(tree, 0.1F), BehaviorStatus::Success);
    EXPECT_TRUE(trees.getValue(tree, "done").getBool());

    // A reset clears the memory of the node, which counts its ticks again.
    trees.reset(tree);
    EXPECT_EQ(trees.tick(tree, 0.1F), BehaviorStatus::Running);

    EXPECT_EQ(resultOf([&] { trees.setNodeValue(1, "done", {}); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(resultOf([&] { static_cast<void>(trees.create(0, {.description = describe("test.missing", {}), .blackboard = {}, .next = nullptr})); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(resultOf([&] { static_cast<void>(trees.create(0, {.description = describe("wait", {{"count", core::Variant::fromInteger(1)}}), .blackboard = {}, .next = nullptr})); }), HAYLEN_RESULT_INVALID);

    nodes.remove(kind);
    EXPECT_EQ(resultOf([&] { static_cast<void>(trees.tick(tree, 0.1F)); }), HAYLEN_RESULT_FAILED);
    trees.release(tree);
    EXPECT_EQ(resultOf([&] { static_cast<void>(trees.tick(tree, 0.1F)); }), HAYLEN_RESULT_STALE);
}

TEST_F(AiServicesTest, AStateThatReleasesItsMachineIsTheLastThatRuns) {
    const StateMachinesClient machines = fixture.engine().getClient<StateMachinesClient>();
    std::string journal;
    Recorder idle("idle", journal);
    Dying dying(machines);
    dying.machine = machines.create(0, {.initial = "dying", .next = nullptr});
    machines.addState(dying.machine, "dying", dying.getClient());
    machines.addState(dying.machine, "idle", idle.getClient());

    machines.update(dying.machine, 0.5F);
    EXPECT_EQ(journal, "");
    EXPECT_EQ(resultOf([&] { machines.update(dying.machine, 0.5F); }), HAYLEN_RESULT_STALE);
}

// A state machine of a plugin runs the objects of its states and enters its initial state at its first update, and a utility selector scores its considerations with the shapes of the engine and of plugins.
TEST_F(AiServicesTest, MachinesRunTheStatesOfPluginsAndSelectorsScoreWithTheShapesOfPlugins) {
    const StateMachinesClient machines = fixture.engine().getClient<StateMachinesClient>();
    std::string journal;
    Recorder idle("idle", journal);
    Recorder chase("chase", journal);
    const HaylenHandle machine = machines.create(0, {.initial = "idle", .next = nullptr});
    machines.addState(machine, "idle", idle.getClient());
    machines.addState(machine, "chase", chase.getClient());

    machines.update(machine, 0.5F);
    machines.change(machine, "chase");
    machines.update(machine, 0.25F);
    EXPECT_EQ(journal, "+idle idle -idle +chase chase ");
    EXPECT_EQ(machines.getCurrent(machine), "chase");
    EXPECT_EQ(machines.getPrevious(machine), "idle");
    EXPECT_FLOAT_EQ(machines.getElapsed(machine), 0.25F);
    EXPECT_EQ(resultOf([&] { machines.change(machine, "flee"); }), HAYLEN_RESULT_INVALID);

    const UtilitySelectorsClient selectors = fixture.engine().getClient<UtilitySelectorsClient>();
    Step step;
    fixture.engine().getClient<CurveShapesClient>().add("test.step", step.getClient(), test::Owners::make(fixture.engine()));
    const HaylenHandle selector = selectors.create(0, {.tolerance = 0.0F, .seed = 7, .next = nullptr});
    const CurveShapeClient::Curve curve{.slope = 1.0F, .exponent = 1.0F, .shift = 0.0F, .offset = 0.0F, .next = nullptr};
    const std::uint32_t attack = selectors.addOption(selector, "attack", 1.0F);
    const std::uint32_t range = selectors.addConsideration(selector, attack, {.name = "range", .minimum = 0.0F, .maximum = 10.0F, .shape = "test.step", .curve = curve, .next = nullptr});
    const std::uint32_t flee = selectors.addOption(selector, "flee", 1.0F);
    const std::uint32_t danger = selectors.addConsideration(selector, flee, {.name = "danger", .minimum = 0.0F, .maximum = 1.0F, .shape = "linear", .curve = curve, .next = nullptr});

    selectors.setInput(selector, attack, range, 8.0F);
    selectors.setInput(selector, flee, danger, 0.4F);
    EXPECT_FLOAT_EQ(selectors.score(selector, attack), 1.0F);
    EXPECT_EQ(selectors.choose(selector).option, attack);

    selectors.setInput(selector, attack, range, 2.0F);
    EXPECT_FLOAT_EQ(selectors.score(selector, attack), 0.1F);
    EXPECT_EQ(selectors.choose(selector).option, flee);

    EXPECT_EQ(resultOf([&] { static_cast<void>(selectors.addConsideration(selector, flee, {.name = "noise", .minimum = 0.0F, .maximum = 1.0F, .shape = "test.missing", .curve = curve, .next = nullptr})); }), HAYLEN_RESULT_NOT_FOUND);
    EXPECT_EQ(resultOf([&] { static_cast<void>(selectors.addConsideration(selector, flee, {.name = "noise", .minimum = 0.0F, .maximum = 1.0F, .shape = "added", .curve = curve, .next = nullptr})); }), HAYLEN_RESULT_INVALID);
}

} // namespace haylen::ai
