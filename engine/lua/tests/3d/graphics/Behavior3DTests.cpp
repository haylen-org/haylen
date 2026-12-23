#include <gtest/gtest.h>

#include <string>

#include "support/BehaviorModel.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::graphics3d {

// Runs the behavior graphs of the house of `test::BehaviorModel` from Lua on the headless engine.
class Behavior3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        // clang-format off
        fixture.runLua(R"(
            assets = require('haylen.assets')
            graphics3d = require('haylen.graphics3d')
            m = require('haylen.math')
            nodes3d = require('haylen.nodes3d')
            world = require('haylen.nodes').newWorld()
            tree = nodes3d.tree(world)
            heard = {}
            function place(path)
                local root = assets.load(path):instantiate(tree)
                return root, graphics3d.behavior(root:component('behavior3d'))
            end
            function ray(x)
                return m.ray3d(m.vec3(x, 0.25, 5), m.vec3(0, 0, -1))
            end
        )");
        // clang-format on
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    // The message of the failure of a call, or an empty text when nothing failed.
    std::string failure(const std::string& source) {
        const std::string result = lua(source);
        return result.starts_with("error: ") ? result : std::string();
    }

    test::LuaFixture fixture{test::BehaviorModel::getPackageFiles()};
};

// A model names its graphs and the one it runs, and the behavior of a copy lists the events and variables of that graph by their names and types.
TEST_F(Behavior3DTest, DescribesTheGraphOfACopy) {
    fixture.runLua("root, behavior = place('house.glb')");
    EXPECT_EQ(lua("return table.concat(behavior.model.behaviors, ' ') .. ' ' .. behavior.model.behavior .. ' ' .. behavior.graph"), "house raise broken house");
    EXPECT_EQ(lua("return tostring(behavior.component.node == root) .. ' ' .. tostring(behavior.problem) .. ' ' .. tostring(behavior.paused) .. ' ' .. behavior.time"), "true nil false 0.0");
    EXPECT_EQ(lua("local open = behavior.events[1] return #behavior.events .. ' ' .. open.id .. ' ' .. #open.sockets .. ' ' .. open.sockets[1].id .. ' ' .. open.sockets[1].type"), "4 door:open 1 height float");
    EXPECT_EQ(lua("local list = behavior.variables return #list .. ' ' .. list[1].name .. ' ' .. list[1].type .. ' ' .. list[2].name .. ' ' .. list[2].type"), "2 open bool speed float");
    EXPECT_NE(failure("graphics3d.behavior(root:find('House/Door'):component('mesh3d'))").find("behavior3d"), std::string::npos);
}

// The app sends an event with the values it names, and a listener gets the values of an event as one table until its connection or its owner ends.
TEST_F(Behavior3DTest, SendsAndHearsEvents) {
    // clang-format off
    fixture.runLua(R"(
        root, behavior = place('house.glb')
        owner = {}
        behavior:on('door:opened', function(event) heard[#heard + 1] = event.by .. ' ' .. event.height end, {owner = owner})
        behavior:emit('door:open', {height = 3})
    )");
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(lua("return table.concat(heard, ', ') .. ' ' .. root:find('House/Door').y"), "/nodes/1 3.0 3.0");
    fixture.runLua("behavior:emit('door:open')");
    fixture.frames(1);
    EXPECT_EQ(lua("return table.concat(heard, ', ')"), "/nodes/1 3.0, /nodes/1 2.0");

    fixture.runLua("owner = nil collectgarbage() collectgarbage() behavior:emit('door:open')");
    fixture.frames(1);
    EXPECT_EQ(lua("return #heard"), "2");
}

TEST_F(Behavior3DTest, RefusesWhatItsGraphLacks) {
    fixture.runLua("root, behavior = place('house.glb')");
    EXPECT_NE(failure("behavior:emit('door:close')").find("The behavior graph has no event \"door:close\". Pick the \"id\" of one of the \"events\" of the behavior."), std::string::npos);
    EXPECT_NE(failure("behavior:on('door:close', print)").find("The behavior graph has no event \"door:close\"."), std::string::npos);
    EXPECT_NE(failure("behavior:emit('door:open', {width = 3})").find("The event \"door:open\" has no value \"width\". Name its values by the \"id\" of its \"sockets\"."), std::string::npos);
    EXPECT_NE(failure("behavior:emit('door:open', {3})").find("The event \"door:open\" has no value \"1\"."), std::string::npos);
    EXPECT_NE(failure("behavior:emit('door:open', {height = true})").find("The value \"height\" of the event \"door:open\" needs a number."), std::string::npos);
    EXPECT_NE(failure("behavior:setVariable('open', 1)").find("The variable \"open\" needs a boolean."), std::string::npos);
    EXPECT_NE(failure("return behavior:variable('closed')").find("closed"), std::string::npos);
    EXPECT_NE(failure("return behavior:property('/nodes/9/translation')").find("/nodes/9/translation"), std::string::npos);
    EXPECT_NE(failure("behavior:setProperty('/nodes/1/translation', 1)").find("The property \"/nodes/1/translation\" needs a Vec3."), std::string::npos);
    EXPECT_NE(failure("behavior.graph = 'garden'").find("garden"), std::string::npos);

    fixture.runLua("behavior.graph = 'broken'");
    EXPECT_EQ(lua("return tostring(behavior.problem:find('The behavior graph \"broken\" of \"house.glb\" does not run.', 1, true) ~= nil) .. ' ' .. #behavior.events"), "true 0");
    EXPECT_NE(failure("behavior:emit('door:open')").find("does not run"), std::string::npos);
}

// The values of a graph cross as the types of `haylen.math`, whole numbers, booleans and the pointers of the objects of the model.
TEST_F(Behavior3DTest, ReadsAndSetsVariablesAndProperties) {
    // clang-format off
    fixture.runLua(R"(
        root, behavior = place('house.glb')
        paint = '/materials/0/pbrMetallicRoughness/'
        behavior:setVariable('open', true)
        behavior:setVariable('speed', 4)
        behavior:setProperty('/nodes/1/translation', m.vec3(1, 5, 0))
        behavior:setProperty(paint .. 'baseColorFactor', m.color(0, 1, 0, 1))
    )");
    // clang-format on
    EXPECT_EQ(lua("return tostring(behavior:variable('open')) .. ' ' .. behavior:variable('speed')"), "true 4.0");
    EXPECT_EQ(lua("return behavior:property('/nodes/1/translation').y .. ' ' .. root:find('House/Door').y"), "5.0 5.0");
    EXPECT_EQ(lua("local color = behavior:property(paint .. 'baseColorFactor') return color.x .. ' ' .. color.y .. ' ' .. behavior:property(paint .. 'roughnessFactor')"), "0.0 1.0 0.5");
    EXPECT_EQ(lua("return behavior:property('/nodes.length') .. ' ' .. behavior:property('/nodes/1/parent') .. ' ' .. tostring(behavior:property('/nodes/0/parent'))"), "5 /nodes/0 nil");
    EXPECT_EQ(lua("return behavior:property('/nodes/1/globalMatrix'):translation().y"), "5.0");
}

TEST_F(Behavior3DTest, RunsTheGraphThatTheAppPicks) {
    fixture.runLua("root, behavior = place('house.glb') behavior.graph = 'raise'");
    fixture.frames(5, 0.25);
    EXPECT_EQ(lua("return string.format('%.2f %.2f %s', root:find('House/Door').y, behavior.time, behavior.graph)"), "2.00 1.00 raise");
    fixture.runLua("behavior.paused = true");
    fixture.frames(2, 0.25);
    EXPECT_EQ(lua("return string.format('%.2f %s', root:find('House/Door').y, behavior.paused)"), "2.00 true");
    fixture.runLua("behavior.paused = false behavior:restart()");
    fixture.frames(3, 0.25);
    EXPECT_EQ(lua("return string.format('%.2f', root:find('House/Door').y)"), "1.00");
}

// A ray of a pointer presses and enters the nodes of whichever copy it reaches, and the app may tell a copy about one of its nodes itself.
TEST_F(Behavior3DTest, SelectsAndHoversNodes) {
    // clang-format off
    fixture.runLua(R"(
        root, behavior = place('house.glb')
        scenery = graphics3d.renderWorld(world)
        behavior:on('door:pressed', function(event) heard[#heard + 1] = string.format('%s %d %.2f', event.node, event.controller, event.point.x) end)
        behavior:on('door:hover', function(event) heard[#heard + 1] = tostring(event.over) end)
    )");
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(lua("local hit = graphics3d.selectNode(scenery, ray(1.25), {controller = 1}) return string.format('%s %s %.2f %.2f', hit.root == root, hit.node.name, hit.distance, hit.point.y)"), "true Door 5.00 0.25");
    EXPECT_EQ(lua("return tostring(graphics3d.selectNode(scenery, ray(-3)))"), "nil");
    EXPECT_EQ(lua("return graphics3d.hoverNode(scenery, ray(1.25)).node.name"), "Door");
    fixture.frames(1);
    EXPECT_EQ(lua("return table.concat(heard, ', ')"), "/nodes/1 1 1.25, true");
    EXPECT_EQ(lua("return tostring(graphics3d.hoverNode(scenery, nil))"), "nil");
    fixture.frames(1);
    EXPECT_EQ(lua("return heard[3]"), "false");

    EXPECT_EQ(lua("heard = {} local door = root:find('House/Door') return tostring(behavior:select(door, {controller = 3, point = m.vec3(9, 0, 0)})) .. ' ' .. tostring(behavior:hover(door)) .. ' ' .. tostring(behavior:select(root:find('Glass')))"), "true true false");
    fixture.frames(1);
    EXPECT_EQ(lua("return table.concat(heard, ', ')"), "/nodes/1 3 9.00, true");
    EXPECT_NE(failure("graphics3d.selectNode(scenery, ray(0), {pointer = 1})").find("Unknown option \"pointer\"."), std::string::npos);
}

// A script adds the operation of an extension, whose nodes read their inputs and configuration, keep numbers, change the copy, wait and go on.
TEST_F(Behavior3DTest, RunsTheOperationsOfAScript) {
    // clang-format off
    fixture.runLua(R"(
        connection = graphics3d.addBehaviorOperation('VENDOR_test', 'test/run', {
            inputs = {{id = 'amount', type = 'float'}, {id = 'node', type = 'ref'}},
            outputs = {{id = 'result', type = 'float'}},
            entries = {'in'},
            flows = {'out'},
            state = 1,
            run = function(call)
                kept = call
                if call.step == 0 then
                    call:setState(1, call:state(1) + 1)
                    call:setProperty(call:input('node') .. '/translation', m.vec3(0, call:input('amount'), 0))
                    entered = call.entry .. ' ' .. call.configuration.factor[1] .. ' ' .. tostring(call.behavior.component == behavior.component)
                    call:resume(1)
                    return
                end
                call:setOutput('result', call:input('amount') * call.configuration.factor[1] + call:state(1))
                call:follow('out')
            end,
        })
        root, behavior = place('custom.glb')
        behavior:on('done', function(event) heard[#heard + 1] = event.result end)
        behavior:emit('go')
    )");
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(lua("return entered .. ' ' .. root:find('House/Door').y .. ' ' .. table.concat(heard, ' ')"), "in 2 true 3.0 7.0");
    EXPECT_NE(failure("return kept:input('amount')").find("was already released"), std::string::npos);

    fixture.runLua("behavior:emit('go')");
    fixture.frames(1);
    EXPECT_EQ(lua("return table.concat(heard, ' ')"), "7.0 8.0");
    fixture.runLua("connection:disconnect() behavior:emit('go')");
    fixture.frames(1);
    EXPECT_EQ(lua("return #heard"), "2") << "A node whose operation left does nothing.";
}

// An operation gives its sockets from the configuration of each node, and no answer leaves the node without effect.
TEST_F(Behavior3DTest, AsksAScriptForTheSocketsOfANode) {
    // clang-format off
    fixture.runLua(R"(
        graphics3d.addBehaviorOperation('VENDOR_test', 'test/run', {
            sockets = function(configuration, inputs)
                asked = configuration.factor[1] .. ' ' .. inputs.amount .. ' ' .. inputs.node
                if silent then
                    return nil
                end
                return {inputs = {{id = 'amount', type = 'float'}, {id = 'node', type = 'ref'}}, outputs = {{id = 'result', type = 'float'}}, entries = {'in'}, flows = {'out'}}
            end,
            run = function(call)
                call:setOutput('result', call:input('amount'))
                waits = tostring(call:delay('out', 0.2)) .. ' ' .. tostring(call:delay('out', -1))
            end,
        })
        root, behavior = place('custom.glb')
        behavior:on('done', function(event) heard[#heard + 1] = event.result end)
        behavior:emit('go')
    )");
    // clang-format on
    fixture.frames(1, 0.05);
    EXPECT_EQ(lua("return asked .. ' ' .. waits .. ' ' .. #heard"), "2 float ref true false 0");
    fixture.frames(2, 0.2);
    EXPECT_EQ(lua("return table.concat(heard, ' ')"), "3.0");
}

TEST_F(Behavior3DTest, LeavesANodeThatItsOperationDoesNotKnow) {
    // clang-format off
    fixture.runLua(R"(
        graphics3d.addBehaviorOperation('VENDOR_test', 'test/run', {sockets = function() return nil end, run = function() ran = true end})
        root, behavior = place('custom.glb')
        behavior:emit('go')
    )");
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(lua("return tostring(ran) .. ' ' .. tostring(behavior.problem)"), "nil nil");
}

TEST_F(Behavior3DTest, ExplainsAMistakeInAnOperation) {
    fixture.runLua("function add(definition) return graphics3d.addBehaviorOperation('VENDOR_test', 'test/run', definition) end function run() end");
    EXPECT_NE(failure("add({})").find("The behavior operation \"test/run\" needs a function in \"run\", which runs its nodes."), std::string::npos);
    EXPECT_NE(failure("add({run = run, inlets = {}})").find("Unknown option \"inlets\"."), std::string::npos);
    EXPECT_NE(failure("add({run = run, sockets = run, entries = {'in'}})").find("Use one of the two."), std::string::npos);
    EXPECT_NE(failure("add({run = run, inputs = {{type = 'float'}}})").find("The item 1 of \"inputs\" of the behavior operation \"test/run\" needs an \"id\""), std::string::npos);
    EXPECT_NE(failure("add({run = run, inputs = {{id = 'amount', type = 'double'}}})").find("double"), std::string::npos);
    EXPECT_NE(failure("graphics3d.addBehaviorOperation('VENDOR_test', 'run', {run = run})").find("run"), std::string::npos);
    fixture.runLua("add({run = run})");
    EXPECT_NE(failure("add({run = run})").find("test/run"), std::string::npos);
}

// A mistake in the run of a node names what its operation lacks, and a failure that the script lets go reaches the app as every error of its code.
TEST_F(Behavior3DTest, ReportsAFailureOfAnOperation) {
    // clang-format off
    fixture.runLua(R"(
        graphics3d.addBehaviorOperation('VENDOR_test', 'test/run', {
            inputs = {{id = 'amount', type = 'float'}, {id = 'node', type = 'ref'}},
            outputs = {{id = 'result', type = 'float'}},
            entries = {'in'},
            flows = {'out'},
            run = function(call)
                failures = {}
                for _, attempt in ipairs({
                    function() call:input('size') end,
                    function() call:setOutput('size', 1) end,
                    function() call:setOutput('result', true) end,
                    function() call:follow('back') end,
                    function() call:resume(0) end,
                    function() call:state(1) end,
                    function() call:setProperty('/nodes.length', 1) end,
                }) do
                    local _, message = pcall(attempt)
                    failures[#failures + 1] = message
                end
                error('The drill broke.')
            end,
        })
        root, behavior = place('custom.glb')
        behavior:emit('go')
    )");
    // clang-format on
    fixture.frames(1);
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_NE(std::string(fixture.engine().getError()->what()).find("The drill broke."), std::string::npos);
    EXPECT_NE(lua("return failures[1]").find("The behavior operation has no input \"size\". Name it in the \"inputs\" of the operation."), std::string::npos);
    EXPECT_NE(lua("return failures[2]").find("The behavior operation has no output \"size\". Name it in the \"outputs\" of the operation."), std::string::npos);
    EXPECT_NE(lua("return failures[3]").find("The output \"result\" needs a number."), std::string::npos);
    EXPECT_NE(lua("return failures[4]").find("The behavior operation has no output flow \"back\"."), std::string::npos);
    EXPECT_NE(lua("return failures[5]").find("A behavior operation resumes with a step of 1 or more"), std::string::npos);
    EXPECT_NE(lua("return failures[6]").find("The behavior operation keeps 0 numbers for each node, so it has no number 1."), std::string::npos);
    EXPECT_NE(lua("return failures[7]").find("only tells what the model does, so nothing sets it."), std::string::npos);
}

} // namespace haylen::lua::graphics3d
