#include <gtest/gtest.h>

#include <memory>

#include "haylen/core/Engine.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "support/LuaFixture.hpp"
#include "support/SpinnerComponent3D.hpp"

namespace haylen::lua::nodes {

TEST(NodeComponentTest, AddsReadsAndSavesComponentsOfRegisteredTypes) {
    test::LuaFixture fixture;
    fixture.engine().getService<haylen::nodes::NodesPlugin>().getComponentTypes().add(std::make_shared<test::SpinnerComponent3D>(fixture.engine().getTypes()));
    // clang-format off
    fixture.runLua(R"(
        m = require('haylen.math')
        nodes = require('haylen.nodes')
        nodes3d = require('haylen.nodes3d')
        world = nodes.newWorld()
        tree = nodes3d.tree(world)
        wheel = tree:add({name = 'wheel'})
        spin = wheel:addComponent('spinner', {speed = 6, axis = m.vec3(0, 1, 0)})
    )");
    // clang-format on
    // The registry also holds the built-in types, so the test finds the spinner by its name.
    EXPECT_EQ(fixture.lua("local t for _, each in ipairs(nodes.componentTypes()) do if each.name == 'spinner' then t = each end end return t.name .. ' ' .. t.phases[1] .. ' ' .. t.properties[2].name .. ' ' .. t.properties[2].kind .. ' ' .. #t.dimensions .. ' ' .. t.dimensions[1]"), "spinner update axis vec3 1 3");
    EXPECT_EQ(fixture.lua("local axis = spin:get('axis') return spin.type .. ' ' .. tostring(spin.node == wheel) .. ' ' .. spin:get('speed') .. ' ' .. axis.y .. ' ' .. tree.componentCount"), "spinner true 6.0 1.0 1");
    fixture.frames(3);
    EXPECT_EQ(fixture.lua("return string.format('%.2f', wheel.rotation:angle())"), "0.30");

    // A tree whose components run only while the game is paused rests them while it runs.
    EXPECT_EQ(fixture.lua("tree.processMode = 'whenPaused' return tree.processMode"), "whenPaused");
    fixture.frames(3);
    EXPECT_EQ(fixture.lua("tree.processMode = 'inherit' return string.format('%.2f', wheel.rotation:angle())"), "0.30");

    EXPECT_EQ(fixture.lua("local copy = wheel:clone() return #copy:components() .. ' ' .. copy:component('spinner'):get('speed') .. ' ' .. tree.componentCount"), "1 6.0 2");
    EXPECT_EQ(fixture.lua("local saved = wheel:saveComponents() local other = tree:add({}) other:loadComponents(saved) return other:component('spinner'):get('speed') .. ' ' .. saved.spinner.axis[2]"), "6.0 1.0");
    EXPECT_EQ(fixture.lua("spin:set('speed', 2) wheel:removeComponent('spinner') return tostring(spin.valid) .. ' ' .. tostring(wheel:component('spinner'))"), "false nil");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(wheel.addComponent, wheel, 'rocket') return message:match('No component.*')"), "No component type is named \"rocket\". Register it in the component types of the nodes plugin.");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(wheel.addComponent, wheel, 'spinner', {speed = 'fast'}) return message:match('The property.*')"), "The property \"speed\" of the \"spinner\" component takes a number.");
}

// A component type of Lua keeps its values in C++ and calls its script once for each phase with the nodes that are on, until its owner ends, which takes its components out of every tree.
TEST(NodeComponentTest, RunsComponentTypesOfLuaOncePerPhase) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        nodes = require('haylen.nodes')
        nodes3d = require('haylen.nodes3d')
        owner = {}
        calls = {}
        function wobble(list, seconds, phase)
            local total = 0
            for _, node in ipairs(list) do
                total = total + node:component('wobble'):get('speed')
            end
            calls[#calls + 1] = #list .. ':' .. total .. ':' .. phase
        end
        nodes.addComponentType({name = 'wobble', dimensions = {3}, phases = {'update', 'lateUpdate'}, properties = {speed = 2, label = 'calm'}, run = wobble}, {owner = owner})
        worlds = {nodes.newWorld(), nodes.newWorld()}
        trees = {nodes3d.tree(worlds[1]), nodes3d.tree(worlds[2])}
        first = trees[1]:add({name = 'first'})
        first:addComponent('wobble', {speed = 5})
        trees[2]:add({name = 'second'}):addComponent('wobble')
        resting = trees[2]:add({name = 'resting', enabled = false})
        resting:addComponent('wobble')
    )");
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return table.concat(calls, ',')"), "2:7.0:update,2:7.0:lateUpdate");
    EXPECT_EQ(fixture.lua("local t for _, each in ipairs(nodes.componentTypes()) do if each.name == 'wobble' then t = each end end return t.properties[1].name .. ' ' .. t.properties[1].kind .. ' ' .. t.properties[2].name .. ' ' .. first:component('wobble'):get('label')"), "label string speed calm");
    EXPECT_EQ(fixture.lua("return first:saveComponents().wobble.speed"), "5.0");

    // The end of the owner takes the components out, and the type of the same properties comes back, as a module that reloads adds it.
    fixture.runLua("owner = nil collectgarbage() collectgarbage()");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return tostring(first:component('wobble')) .. ' ' .. trees[1].componentCount .. ' ' .. trees[2].componentCount"), "nil 0 0");
    EXPECT_EQ(fixture.lua("again = nodes.addComponentType({name = 'wobble', dimensions = {3}, properties = {speed = 1, label = ''}, run = wobble}) again:disconnect() return tostring(again.connected)"), "false");
    EXPECT_NE(fixture.lua("nodes.addComponentType({name = 'wobble', properties = {speed = true}, run = wobble})").find("holds other properties than the type of the name that the app added before"), std::string::npos);
    EXPECT_NE(fixture.lua("nodes.addComponentType({name = 'Wobble', run = wobble})").find("needs a \"name\" of letters and digits that starts with a lowercase letter"), std::string::npos);
    EXPECT_NE(fixture.lua("nodes.addComponentType({name = 'still'})").find("needs the function \"run\""), std::string::npos);
    EXPECT_NE(fixture.lua("nodes.addComponentType({name = 'still', properties = {list = {}}, run = wobble})").find("takes a boolean, a number, a string, a vector, a quaternion or a color"), std::string::npos);
}

// A property of a type of Lua tells tools its range, its unit and the texts it takes, and refuses any other text everywhere.
TEST(NodeComponentTest, DescribesThePropertiesOfTypesOfLua) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        nodes = require('haylen.nodes')
        properties = {
            speed = {default = 2, range = {min = 0, max = 10, step = 0.5}, unit = 'meters per second', group = 'Motion', hint = 'How fast it walks.'},
            mood = {default = 'calm', options = {'calm', 'angry'}},
        }
        nodes.addComponentType({name = 'guard', properties = properties, run = function() end})
        node = require('haylen.nodes3d').tree(nodes.newWorld()):add({})
        component = node:addComponent('guard', {speed = 3})
        mood, speed = table.unpack(require('haylen.types').describe('GuardComponent').properties)
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return table.concat({speed.range.min, speed.range.max, speed.range.step, speed.unit, speed.group, speed.hint, table.concat(mood.options, '/')}, ' ')"), "0.0 10.0 0.5 meters per second Motion How fast it walks. calm/angry");
    EXPECT_EQ(fixture.lua("component:set('mood', 'angry') return component:get('mood') .. ' ' .. component:get('speed')"), "angry 3.0");
    EXPECT_NE(fixture.lua("component:set('mood', 'sleepy')").find("The property \"mood\" of the \"guard\" component takes one of its options."), std::string::npos);
    EXPECT_NE(fixture.lua("nodes.addComponentType({name = 'other', properties = {speed = {default = 20, range = {min = 0, max = 10}}}, run = print})").find("goes from \"min\" to \"max\" around a default value"), std::string::npos);
    EXPECT_NE(fixture.lua("nodes.addComponentType({name = 'other', properties = {speed = {default = 20, options = {'fast'}}}, run = print})").find("only a text takes \"options\""), std::string::npos);
}

} // namespace haylen::lua::nodes
