#include <gtest/gtest.h>

#include <format>
#include <memory>
#include <string>
#include <string_view>

#include "LeverPlugin.h"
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

// The channels of a color of bright light go above 1, which its text form cannot hold.
TEST(NodeComponentTest, KeepsAColorOfBrightLight) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        m = require('haylen.math')
        nodes = require('haylen.nodes')
        nodes3d = require('haylen.nodes3d')
        nodes.addComponentType({name = 'ember', dimensions = {3}, phases = {'update'}, properties = {glow = m.color('#FF800000')}, run = function() end})
        tree = nodes3d.tree(nodes.newWorld())
        node = tree:add({})
        ember = node:addComponent('ember', {glow = m.color(4, 0.3, 0.1)})
        function show(component)
            local glow = component:get('glow')
            return string.format('%.3f %.3f %.3f %.3f', glow.r, glow.g, glow.b, glow.a)
        end
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return show(ember)"), "4.000 0.300 0.100 1.000");
    EXPECT_EQ(fixture.lua("ember:set('glow', m.color(2.5, 0.001, 0, 0.5)) return show(ember)"), "2.500 0.001 0.000 0.500");
    EXPECT_EQ(fixture.lua("local other = tree:add({}) other:loadComponents(node:saveComponents()) return show(other:component('ember'))"), "2.500 0.001 0.000 0.500");
    EXPECT_EQ(fixture.lua("ember:set('glow', m.color('#80FF0000')) return node:saveComponents().ember.glow"), "#80FF0000");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(ember.set, ember, 'glow', m.color(0 / 0, 0, 0)) return message:match('The property.*')"), "The property \"glow\" holds a value that is not a number.");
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
    for (const std::string_view properties : {"{speed = true}", "{speed = {default = 1, range = {min = 0, max = 9}}, label = ''}"}) {
        EXPECT_NE(fixture.lua(std::format("nodes.addComponentType({{name = 'wobble', properties = {}, run = wobble}})", properties)).find("holds other properties than the type of the name that the app added before"), std::string::npos);
    }

    EXPECT_NE(fixture.lua("nodes.addComponentType({name = 'Wobble', run = wobble})").find("needs a \"name\" of letters and digits that starts with a lowercase letter"), std::string::npos);
    EXPECT_NE(fixture.lua("nodes.addComponentType({name = 'still'})").find("needs a function to call"), std::string::npos);
    EXPECT_NE(fixture.lua("nodes.addComponentType({name = 'still', properties = {list = {}}, run = wobble})").find("takes a boolean, a number, a string, a vector, a quaternion or a color"), std::string::npos);
}

// A type of the app answers its name before the type of the engine that has the same one, and the full name keeps the one of the engine, also in what a node saves and takes back.
TEST(NodeComponentTest, AnswersWithTheTypeOfTheAppBeforeTheOneOfTheEngine) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        nodes = require('haylen.nodes')
        nodes3d = require('haylen.nodes3d')
        world = nodes.newWorld()
        tree = nodes3d.tree(world)
        before = tree:add({name = 'before'})
        before:addComponent('marker3d')
        own = nodes.addComponentType({name = 'marker3d', dimensions = {3}, properties = {speed = 2}, start = function() end})
        node = tree:add({name = 'node'})
        node:addComponent('marker3d', {speed = 5})
        node:addComponent('haylen.marker3d')
        copy = tree:add({name = 'copy'})
        copy:loadComponents(node:saveComponents())
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return tostring(before:component('marker3d')) .. ' ' .. before:component('haylen.marker3d').type"), "nil haylen.marker3d");
    EXPECT_EQ(fixture.lua("local saved = node:saveComponents() return saved.marker3d.speed .. ' ' .. type(saved['haylen.marker3d'])"), "5.0 table");
    EXPECT_EQ(fixture.lua("return copy:component('marker3d'):get('speed') .. ' ' .. tostring(copy:component('haylen.marker3d') ~= nil)"), "5.0 true");

    fixture.runLua("own:disconnect()");
    EXPECT_EQ(fixture.lua("return before:component('marker3d').type .. ' ' .. node:component('marker3d').type .. ' ' .. tostring(node:component('marker3d') == node:component('haylen.marker3d'))"), "marker3d marker3d true");
}

// Turning a node off rests every component under it, also when a listener that hears of it raises an error.
TEST(NodeComponentTest, RestsTheComponentsOfANodeThatGoesOffWhenAListenerFails) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        nodes = require('haylen.nodes')
        nodes.addComponentType({name = 'counter', dimensions = {2}, phases = {'update'}, run = function(list) running = #list end})
        tree = require('haylen.nodes2d').tree(nodes.newWorld())
        level = tree:add({name = 'level', children = {{name = 'enemy', components = {counter = {}}}}})
        tree:add({components = {counter = {}}})
        level:on('enabledChanged', function() error('Busy.') end)
    )");
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("local ended = pcall(function() level.enabled = false end) return running .. ' ' .. tostring(ended)"), "2 false");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return running"), "1");

    // The same holds for a node that rests because it moves under one that is off.
    // clang-format off
    fixture.runLua(R"(
        mover = tree:add({components = {counter = {}}})
        mover:on('parentChanged', function() error('Busy.') end)
    )");
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("local ended = pcall(function() mover:reparent(level) end) return running .. ' ' .. tostring(ended)"), "2 false");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return running"), "1");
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

// Every hook of a component runs with its own `self`, which starts in the first phase that finds its node on, keeps the state of the script, reads and writes the properties, and stops once with the component, its node or its type.
TEST(NodeComponentTest, RunsTheHooksOfEachComponent) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        nodes = require('haylen.nodes')
        calls = {}
        local function note(name)
            return function(self, seconds)
                calls[#calls + 1] = self.node.name .. '.' .. name .. (seconds and seconds > 0 and '+' or '')
            end
        end
        properties = {health = 10}
        for index = 1, 40 do
            properties['mark' .. index] = index
        end
        guards = nodes.addComponentType({
            name = 'guard',
            properties = properties,
            start = note('start'), stop = note('stop'), fixedUpdate = note('fixedUpdate'), update = note('update'), lateUpdate = note('lateUpdate'), afterTransforms = note('afterTransforms'),
            methods = {
                hurt = function(self, amount)
                    self.health = self.health - amount
                    self.hits = (self.hits or 0) + 1
                    return self.health
                end,
            },
        })
        world = nodes.newWorld()
        tree = require('haylen.nodes2d').tree(world)
        first = tree:add({name = 'a'})
        component = first:addComponent('guard', {health = 5})
        second = tree:add({name = 'b', enabled = false})
        second:addComponent('guard')
        early = tostring(component.instance)
        function taken()
            local list = calls
            calls = {}
            return table.concat(list, ' ')
        end
    )");
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return early .. ' ' .. taken()"), "nil a.start a.fixedUpdate+ a.update+ a.lateUpdate+ a.afterTransforms+");

    EXPECT_EQ(fixture.lua("local self = component.instance return self:hurt(2) .. ' ' .. component:get('health') .. ' ' .. self.hits .. ' ' .. tostring(self.component == component) .. ' ' .. tostring(self.missing) .. ' ' .. tostring(self == component.instance)"), "3.0 3.0 1 true nil true");
    fixture.runLua("first.enabled = false second.enabled = true");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return taken()"), "b.start b.fixedUpdate+ b.update+ b.lateUpdate+ b.afterTransforms+");

    // A clone starts over, and each way out stops a script that started once and one that never started not at all.
    fixture.runLua("late = 0 self = component.instance require('haylen.events').on('ping', function() late = late + 1 end, {owner = self}) copy = first:clone() copy.name = 'c' component:remove() require('haylen.events').emit('ping')");
    EXPECT_EQ(fixture.lua("return taken() .. ' ' .. late .. ' ' .. tostring(copy:component('guard').instance)"), "a.stop 0 nil");
    fixture.runLua("copy:destroy() second:destroy()");
    EXPECT_EQ(fixture.lua("return taken()"), "b.stop");
    fixture.runLua("tree:add({name = 'd'}):addComponent('guard')");
    fixture.frames(1);
    fixture.runLua("calls = {} guards:disconnect()");
    EXPECT_EQ(fixture.lua("return taken()"), "d.stop");

    EXPECT_NE(fixture.lua("nodes.addComponentType({name = 'other', update = 'often'})").find("The \"update\" of the component type \"other\" must be a function."), std::string::npos);
    EXPECT_NE(fixture.lua("nodes.addComponentType({name = 'other', update = print, properties = {hurt = 1}, methods = {hurt = print}})").find("takes the name of a field or a method of \"self\""), std::string::npos);
    EXPECT_NE(fixture.lua("nodes.addComponentType({name = 'other', update = print, phases = {'update'}})").find("call its function \"run\", which it lacks"), std::string::npos);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// A hook that destroys other nodes and its own in the middle of a phase leaves no call for a component that went, and what a script owned went with it.
TEST(NodeComponentTest, CallsNoHookOfANodeThatWentInThePhase) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        nodes = require('haylen.nodes')
        calls = {}
        all = {}
        nodes.addComponentType({
            name = 'mine',
            stop = function(self) calls[#calls + 1] = 'stop' .. (self.node.valid and '' or '!') end,
            update = function(self)
                calls[#calls + 1] = 'update'
                for _, node in ipairs(all) do
                    if node.valid then
                        node:destroy()
                    end
                end
            end,
        })
        tree = require('haylen.nodes3d').tree(nodes.newWorld())
        for index = 1, 4 do
            all[index] = tree:add({name = 'mine' .. index})
            all[index]:addComponent('mine')
        end
    )");
    // clang-format on
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return table.concat(calls, ' ')"), "update stop");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// The events of a type reach its components with `self` first: those of the node, those of a component of the engine and those that a type of the app or of a plugin of C tells, and a component that the node lacks ends the script with a sentence.
TEST(NodeComponentTest, HearsTheEventsOfItsNodeAndOfOtherComponents) {
    test::LuaFixture fixture{{}, nullptr, {.appPlugins = {{.id = "c-levers", .entry = &haylen_plugin_c_levers}}}};
    // clang-format off
    fixture.runLua(R"(
        nodes = require('haylen.nodes')
        physics3d = require('haylen.physics3d')
        heard = {}
        nodes.addComponentType({name = 'bell', emits = {'ring'}, update = function() end})
        nodes.addComponentType({
            name = 'listener',
            properties = {label = 'x'},
            events = {
                node = {childAdded = function(self, child) heard[#heard + 1] = self.label .. ' child ' .. child.name end},
                body3d = {contactBegin = function(self, event) heard[#heard + 1] = self.label .. ' met ' .. event.node.name end},
                bell = {ring = function(self, event) heard[#heard + 1] = self.label .. ' ring ' .. event.count end},
                lever = {pulled = function(self, event) heard[#heard + 1] = string.format('%s pull %.1f', self.label, event.force) end},
            },
        })
        world = nodes.newWorld()
        physics = physics3d.world(world)
        tree = require('haylen.nodes3d').tree(world)
        tree:add({name = 'floor', position = {0, -0.5, 0}}):addComponent('body3d', {type = 'static', size = {10, 1, 10}})
        ball = tree:add({name = 'ball', position = {0, 0.55, 0}, components = {body3d = {shape = 'box'}, bell = {}, lever = {}, listener = {label = 'one'}}})
        bell = ball:component('bell')
        apart = {}
        bell:on('ring', function(event) apart[#apart + 1] = event.count end)
        contact = ball:component('body3d'):on('contactBegin', function(event) apart[#apart + 1] = event.node.name end)
    )");
    // clang-format on
    fixture.frames(1);
    fixture.runLua("ball:add({name = 'tail'}) bell:emit('ring', {count = 3}) ball:component('lever'):set('force', 1.5)");
    fixture.frames(1);
    for (int step = 0; step < 30; ++step) {
        fixture.runLua("physics:step(1 / 60)");
        fixture.frames(1);
    }

    EXPECT_EQ(fixture.lua("ball:removeComponent('listener') bell:emit('ring', {count = 4}) ball:add({name = 'late'}) return table.concat(heard, ',')"), "one child tail,one ring 3,one pull 1.5,one met floor");
    EXPECT_EQ(fixture.lua("return table.concat(apart, ',') .. ' ' .. tostring(contact.connected)"), "3,floor,4 true");
    EXPECT_NE(fixture.lua("bell:emit('toll')").find("Listen to one of \"ring\"."), std::string::npos);
    EXPECT_NE(fixture.lua("ball:component('body3d'):emit('contactBegin')").find("tells its events by itself"), std::string::npos);
    EXPECT_EQ(fixture.lua("local events = {} for _, each in ipairs(nodes.componentTypes()) do events[each.name] = table.concat(each.events, ' ') end return events.lever .. ',' .. events.bell .. ',' .. events.visibility3d"), "pulled,ring,enter exit");
    EXPECT_EQ(fixture.engine().getError(), nullptr);

    fixture.runLua("bare = tree:add({name = 'bare'}) broken = bare:addComponent('listener')");
    fixture.frames(1);
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_NE(std::string(fixture.engine().getError()->what()).find("which the node lacks"), std::string::npos);
}

} // namespace haylen::lua::nodes
