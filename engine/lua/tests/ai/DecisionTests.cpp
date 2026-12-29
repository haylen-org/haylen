#include <gtest/gtest.h>

#include <cstdint>
#include <string>

#include "haylen/ai/BehaviorNodeProvider.hpp"
#include "haylen/ai/BehaviorNodesClient.hpp"
#include "haylen/ai/BehaviorTreesClient.hpp"
#include "haylen/ai/CurveShapeProvider.hpp"
#include "haylen/ai/CurveShapesClient.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Variant.hpp"
#include "support/LuaFixture.hpp"
#include "support/Owners.hpp"

namespace haylen::lua::ai {

class DecisionTest : public ::testing::Test {
  protected:
    void SetUp() override {
        fixture.runLua("ai = require('haylen.ai') m = require('haylen.math')");
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    // A kind of behavior node of a plugin that writes the value of its option `mark` under `seen` in the blackboard and answers what its first child answers.
    class Marker final : public haylen::ai::BehaviorNodeProvider {
      public:
        explicit Marker(haylen::ai::BehaviorTreesClient service) noexcept : trees(service) {}

        [[nodiscard]] std::uint32_t getMemorySize() override {
            return 0;
        }

        [[nodiscard]] haylen::ai::BehaviorStatus tick(const haylen::ai::BehaviorNodeClient::Step& step) override {
            trees.setNodeValue(step.node, "seen", *step.options.find("mark"));
            return trees.tickChild(step.node, 0, step.deltaSeconds);
        }

      private:
        haylen::ai::BehaviorTreesClient trees;
    };

    // A shape of response curves of a plugin that gives every input the utility of a half.
    class Half final : public haylen::ai::CurveShapeProvider {
      public:
        [[nodiscard]] float evaluate(float, const haylen::ai::CurveShapeClient::Curve&) override {
            return 0.5F;
        }
    };

    test::LuaFixture fixture;
};

TEST_F(DecisionTest, TicksBehaviorTreesWithLuaLeaves) {
    // clang-format off
    fixture.runLua(R"(
        log = {}
        guard = ai.newBehaviorTree(ai.selector({
            ai.sequence({
                ai.condition(function(board) return board.enemy ~= nil end),
                ai.action(function(board, dt)
                    board.distance = board.distance - 10 * dt
                    log[#log + 1] = 'chase'
                    if board.distance <= 0 then return 'success' end
                    return 'running'
                end),
            }),
            ai.action(function(board) log[#log + 1] = 'patrol' return true end),
        }), {distance = 15})
    )");
    // clang-format on
    EXPECT_EQ(lua("return guard:tick(1) .. ' ' .. table.concat(log, ',')"), "success patrol");
    EXPECT_EQ(lua("guard.blackboard.enemy = 'player' return guard:tick(1) .. ' ' .. guard:tick(1) .. ' ' .. guard.status"), "running success success");
    EXPECT_EQ(lua("return table.concat(log, ',') .. ' ' .. guard.nodeCount .. ' ' .. guard.time"), "patrol,chase,chase 5 3.0");
    EXPECT_EQ(lua("guard.blackboard = {distance = 5, enemy = 'wolf'} return guard:tick(1) .. ' ' .. guard.blackboard.distance"), "success -5.0");
    EXPECT_NE(lua("guard.blackboard = 5").find("table expected"), std::string::npos);

    // clang-format off
    fixture.runLua(R"(
        count = 0
        timers = ai.newBehaviorTree(ai.sequence({
            ai.wait(0.5),
            ai.cooldown(ai.action(function() count = count + 1 end), 1),
            ai.repeater(ai.succeeder(ai.inverter(ai.action(function() return false end))), 2),
            ai.retry(ai.condition(function() return count > 0 end), 3),
            ai.timeout(ai.failer(ai.action(function() return 'success' end)), 1),
        }))
    )");
    // clang-format on
    EXPECT_EQ(lua("return timers:tick(0.25) .. ' ' .. timers:tick(0.25) .. ' ' .. count"), "running running 1");
    EXPECT_EQ(lua("return timers:tick(0.25) .. ' ' .. timers:tick(0.25)"), "failure running");
    EXPECT_EQ(lua("timers:reset() return timers.status"), "success");
    EXPECT_EQ(lua("local both = ai.newBehaviorTree(ai.parallel({ai.action(function() return true end), ai.action(function() return 'running' end)}, 1)) return both:tick(0)"), "success");

    fixture.runLua("broken = ai.newBehaviorTree(ai.action(function() return 'maybe' end))");
    EXPECT_NE(lua("broken:tick(0)").find("unknown status \"maybe\""), std::string::npos);
    EXPECT_NE(lua("broken:tick(0)").find("unknown status \"maybe\""), std::string::npos);
    EXPECT_NE(lua("ai.newBehaviorTree(ai.action(function() return 1 end)):tick(0)").find("A behavior tree action must return a status name, a boolean or nothing."), std::string::npos);
    EXPECT_NE(lua("ai.newBehaviorTree(ai.parallel({}, 1))").find("parallel node"), std::string::npos);
    EXPECT_NE(lua("local tree tree = ai.newBehaviorTree(ai.action(function() tree:tick(0) end)) tree:tick(0)").find("already ticking"), std::string::npos);
}

TEST_F(DecisionTest, RefusesToResetATreeWhileItTicks) {
    EXPECT_NE(lua("local tree tree = ai.newBehaviorTree(ai.parallel({ai.action(function() tree:reset() return 'running' end), ai.action(function() return 'running' end)}, 1)) tree:tick(0)").find("The behavior tree cannot reset while it ticks. Call \"reset\" after \"tick\" returns."), std::string::npos);

    // A tick that failed leaves the tree ready for the next one.
    EXPECT_EQ(lua("local calls, tree = 0 tree = ai.newBehaviorTree(ai.action(function() calls = calls + 1 if calls == 1 then tree:reset() end end)) local ticked = pcall(tree.tick, tree, 0) return tostring(ticked) .. ' ' .. tree:tick(0)"), "false success");
}

TEST_F(DecisionTest, TakesTheCountsOfRepeatersRetriesAndParallelNodesAsOptional) {
    EXPECT_EQ(lua("local forever = ai.newBehaviorTree(ai.repeater(ai.action(function() return true end))) return forever:tick(0) .. ' ' .. forever:tick(0) .. ' ' .. tostring(ai.repeater(ai.wait(1)).count)"), "running running nil");
    EXPECT_EQ(lua("local stubborn = ai.newBehaviorTree(ai.retry(ai.action(function() return false end))) return stubborn:tick(0) .. ' ' .. stubborn:tick(0)"), "running running");

    // A parallel node without a count waits for every child to succeed.
    fixture.runLua("done = false all = ai.newBehaviorTree(ai.parallel({ai.action(function() return true end), ai.action(function() return done or 'running' end)}))");
    EXPECT_EQ(lua("local first = all:tick(0) done = true return first .. ' ' .. all:tick(0) .. ' ' .. ai.parallel({ai.wait(1), ai.wait(2)}).count"), "running success 2");
    EXPECT_NE(lua("ai.cooldown(ai.wait(1))").find("bad argument #2 to 'cooldown' (number expected, got no value)"), std::string::npos);
}

TEST_F(DecisionTest, RejectsDescriptionsWithKeysTheirKindDoesNotHave) {
    EXPECT_NE(lua("ai.newBehaviorTree({kind = 'wait', second = 2})").find("Unknown option \"second\"."), std::string::npos);
    EXPECT_NE(lua("ai.newBehaviorTree({kind = 'action', fn = function() end, count = 2})").find("Unknown option \"count\"."), std::string::npos);
    EXPECT_NE(lua("ai.newBehaviorTree({kind = 'sequence', children = {}, seconds = 1})").find("Unknown option \"seconds\"."), std::string::npos);
    EXPECT_NE(lua("ai.newBehaviorTree({kind = 'wait', seconds = 'long'})").find("The option \"seconds\""), std::string::npos);
    EXPECT_NE(lua("ai.newBehaviorTree({kind = 'loop'})").find("Unknown behavior tree node \"loop\". The kind of a node is \"sequence\", \"selector\", \"parallel\", \"inverter\", \"succeeder\", \"failer\", \"repeater\", \"retry\", \"cooldown\", \"timeout\", \"wait\", \"condition\", \"action\", or the name of a kind that a plugin added, such as \"combat.attack\"."), std::string::npos);
    EXPECT_NE(lua("ai.newBehaviorTree({})").find("Unknown behavior tree node \"nil\"."), std::string::npos);
    EXPECT_NE(lua("ai.newBehaviorTree({kind = 'condition'})").find("A behavior tree leaf needs a function in \"fn\", not nil."), std::string::npos);
    EXPECT_EQ(lua("return ai.newBehaviorTree({kind = 'wait', seconds = 1}):tick(1)"), "success");
}

TEST_F(DecisionTest, ReadsDeepTreesAndRejectsDescriptionsThatContainThemselves) {
    EXPECT_EQ(lua("local node = ai.action(function() return 'success' end) for level = 1, 40 do node = ai.sequence({node}) end local tree = ai.newBehaviorTree(node) return tree:tick(0) .. ' ' .. tree.nodeCount"), "success 41");
    // A description may appear twice in a tree as long as it does not contain itself.
    EXPECT_EQ(lua("local shared = ai.succeeder(ai.action(function() return false end)) return ai.newBehaviorTree(ai.sequence({shared, ai.inverter(shared)})):tick(0)"), "failure");
    EXPECT_NE(lua("local loop = ai.sequence({}) loop.children[1] = ai.inverter(loop) ai.newBehaviorTree(loop)").find("A behavior tree description contains itself."), std::string::npos);
    EXPECT_NE(lua("local node = ai.action(function() end) for level = 1, 200000 do node = ai.inverter(node) end ai.newBehaviorTree(node)").find("A behavior tree nests deeper than 256 levels."), std::string::npos);
    // The deepest tree builds, ticks, resets and goes away within the smallest native stack, the one of a Windows thread.
    EXPECT_EQ(lua("local node = ai.action(function() return 'success' end) for level = 1, 255 do node = ai.inverter(node) end local tree = ai.newBehaviorTree(node) local first = tree:tick(0) tree:reset() local count = tree.nodeCount tree = nil collectgarbage() return first .. ' ' .. count"), "failure 256");
}

TEST_F(DecisionTest, ChoosesByUtility) {
    // clang-format off
    fixture.runLua(R"(
        brain = ai.newUtilitySelector({
            {name = 'attack', considerations = {
                {name = 'health', input = function(bot) return bot.health end, maximum = 100},
                {name = 'near', input = function(bot) return bot.distance end, maximum = 200, curve = {slope = -1, offset = 1}},
            }},
            {name = 'flee', weight = 0.9, considerations = {
                {name = 'danger', input = function(bot) return bot.health end, maximum = 100, curve = {shape = 'polynomial', slope = -1, exponent = 2, offset = 1}},
            }},
        })
        bot = {health = 100, distance = 50}
    )");
    // clang-format on
    EXPECT_EQ(lua("return brain:choose(bot)"), "attack");
    EXPECT_EQ(lua("bot.health = 20 local name, score = brain:choose(bot) return name .. ' ' .. string.format('%.3f', score)"), "flee 0.864");
    // Each of the two factors of the attack is made up for separately: 0.2 becomes 0.28 and 0.75 becomes 0.84375.
    EXPECT_EQ(lua("return string.format('%.3f', brain:score('flee', bot)) .. ' ' .. string.format('%.3f', brain:score(1, bot))"), "0.864 0.236");
    EXPECT_EQ(lua("return brain:choose(bot, {random = m.random(1), tolerance = 1})"), "flee");
    EXPECT_NE(lua("return brain:choose(bot, {tolerance = 1})").find("needs the option \"random\""), std::string::npos);
    EXPECT_EQ(lua("bot.health = 100 local name, score = brain:choose(bot, {random = m.random(1), tolerance = 2}) return name .. ' ' .. tostring(score > 0)"), "attack true");
    EXPECT_EQ(lua("return table.concat(brain.options, ',')"), "attack,flee");
    EXPECT_EQ(lua("bot.health = 100 bot.distance = 200 return tostring(brain:choose(bot))"), "nil");
    EXPECT_NE(lua("brain:score('sleep', bot)").find("unknown option"), std::string::npos);
    EXPECT_NE(lua("ai.newUtilitySelector({{name = 'x', considerations = {{input = function() return 0 end, curve = {shape = 'wave'}}}}})").find("Unknown curve shape \"wave\"."), std::string::npos);
    EXPECT_NE(lua("ai.newUtilitySelector({{name = 'x', considerations = {{input = function() return 'high' end}}}}):choose({})").find("A utility input must return a number, not string."), std::string::npos);
    EXPECT_NE(lua("ai.newUtilitySelector({'attack'})").find("An option of a utility selector must be a table, not string."), std::string::npos);
    EXPECT_NE(lua("ai.newUtilitySelector({{name = 'x'}})").find("The \"considerations\" of an option of a utility selector must be a table, not nil."), std::string::npos);
    EXPECT_NE(lua("ai.newUtilitySelector({{name = 'x', considerations = {3}}})").find("A consideration of a utility selector must be a table, not number."), std::string::npos);
    EXPECT_NE(lua("ai.newUtilitySelector({{name = 'x', considerations = {{maximum = 3}}}})").find("The \"input\" of a consideration of a utility selector must be a function, not nil."), std::string::npos);
}

TEST_F(DecisionTest, InputsScoreTheirOwnSelectorAgain) {
    // clang-format off
    fixture.runLua(R"(
        nested = ai.newUtilitySelector({
            {name = 'inner', considerations = {{input = function() return 0.5 end}}},
            {name = 'outer', considerations = {
                {input = function(context) return nested:score('inner', context) end},
                {input = function() return 1 end},
            }},
        })
    )");
    // clang-format on
    EXPECT_EQ(lua("return nested:score('outer', {}) .. ' ' .. nested:choose({})"), "0.625 outer");
}

TEST_F(DecisionTest, SpreadsInfluence) {
    // clang-format off
    fixture.runLua(R"(
        threat = ai.newInfluenceMap({columns = 20, rows = 10, cellSize = 10, x = 100, y = 0})
        threat:stamp(155, 55, 1, 30)
        threat:propagate(0.5, 0.5)
        allies = ai.newInfluenceMap({columns = 20, rows = 10, cellSize = 10, x = 100, y = 0})
        allies:fill(1)
        allies:add(threat, -1)
        allies:scale(2)
    )");
    // clang-format on
    EXPECT_EQ(lua("return threat.columns .. ' ' .. threat.rows .. ' ' .. threat.cellSize .. ' ' .. threat.origin.x .. ' ' .. #threat:values()"), "20 10 10.0 100.0 200");
    EXPECT_EQ(lua("local x, y, value = threat:findHighest(150, 50, 100) return x .. ' ' .. y .. ' ' .. tostring(value > 0.5)"), "155.0 55.0 true");
    EXPECT_EQ(lua("local x, y = threat:findLowest(285, 5, 1) return x .. ' ' .. y .. ' ' .. tostring(threat:findLowest(-500, 0, 1))"), "285.0 5.0 nil");
    EXPECT_EQ(lua("return tostring(threat:sample(155, 55) > 0.5) .. ' ' .. tostring(threat:get(5, 5) > threat:get(9, 5)) .. ' ' .. allies:get(0, 0)"), "true true 2.0");
    EXPECT_EQ(lua("threat:set(0, 0, 3) local x, y = threat:cellCenter(0, 0) return threat:get(0, 0) .. ' ' .. x .. ' ' .. y"), "3.0 105.0 5.0");
    EXPECT_EQ(lua("threat:stamp(105, 5, 1, 20, 'constant') return threat:get(0, 0)"), "4.0");
    EXPECT_EQ(lua("local x, y, value = threat:findHighest(150, 50, math.huge) return x .. ' ' .. y .. ' ' .. value .. ' ' .. threat:sample(0 / 0, 55) .. ' ' .. tostring(threat:findHighest(0 / 0, 0, 10))"), "105.0 5.0 4.0 0.0 nil");
    EXPECT_NE(lua("threat:stamp(0, 0, 1, 10, 'spiky')").find("unknown value 'spiky'"), std::string::npos);
    EXPECT_NE(lua("threat:get(20, 0)").find("The cell (20, 0) is outside the influence map, whose columns go from 0 to 19 and rows from 0 to 9."), std::string::npos);
    EXPECT_NE(lua("threat:set(-1, 3, 1)").find("The cell (-1, 3) is outside"), std::string::npos);
    EXPECT_NE(lua("ai.newInfluenceMap({columns = 0, rows = 1})").find("at least one cell"), std::string::npos);
    EXPECT_NE(lua("ai.newInfluenceMap({columns = 1, rows = 1, cellSize = 0 / 0})").find("An influence map needs at least one cell on each side and a finite cell size above 0."), std::string::npos);
    EXPECT_NE(lua("ai.newInfluenceMap({columns = 1, rows = 1, cellSize = math.huge})").find("finite cell size above 0"), std::string::npos);
}

// A tree of a script names the kinds of nodes of plugins with their options and children, whose nodes share the blackboard of the engine with the script, and a consideration names the shapes of plugins.
TEST_F(DecisionTest, NamesTheKindsOfNodesAndTheShapesOfCurvesThatPluginsAdd) {
    core::Engine& engine = fixture.engine();
    Marker marker(engine.getClient<haylen::ai::BehaviorTreesClient>());
    Half half;
    engine.getClient<haylen::ai::BehaviorNodesClient>().add("test.marker", marker.getClient(), test::Owners::make(engine));
    engine.getClient<haylen::ai::CurveShapesClient>().add("test.half", half.getClient(), test::Owners::make(engine));

    fixture.runLua("tree = ai.newBehaviorTree(ai.sequence({ai.node('test.marker', {mark = 'wall'}, {ai.action(function() return 'running' end)})}))");
    EXPECT_EQ(lua("return tostring(tree:get('seen')) .. ' ' .. tree:tick(0)"), "nil running");
    EXPECT_EQ(lua("return tree:get('seen')"), "wall");
    EXPECT_EQ(lua("tree:set('seen', nil) return tostring(tree:get('seen'))"), "nil");
    EXPECT_NE(lua("ai.newBehaviorTree(ai.node('test.missing'))").find("No kind of behavior node is named \"test.missing\"."), std::string::npos);
    EXPECT_NE(lua("ai.node('marker')").find("The kind of a node of a plugin is its name"), std::string::npos);
    EXPECT_NE(lua("ai.newBehaviorTree({kind = 'test.marker', fn = print})").find("Unknown option \"fn\"."), std::string::npos);

    fixture.runLua("brain = ai.newUtilitySelector({{name = 'rest', considerations = {{name = 'calm', input = function() return 0.9 end, curve = {shape = 'test.half'}}}}})");
    EXPECT_EQ(lua("local name, score = brain:choose() return name .. ' ' .. score"), "rest 0.5");
    EXPECT_NE(lua("ai.newUtilitySelector({{name = 'x', considerations = {{input = function() return 0 end, curve = {shape = 'test.wave'}}}}})").find("No shape of response curves is named \"test.wave\"."), std::string::npos);
}

} // namespace haylen::lua::ai
