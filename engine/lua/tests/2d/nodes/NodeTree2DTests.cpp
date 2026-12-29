#include <gtest/gtest.h>

#include "support/LuaFixture.hpp"
#include "support/TestFiles.hpp"

namespace haylen::lua::nodes2d {

TEST(Nodes2DTest, BuildsSavesAndDestroysTreesFromLua) {
    test::LuaFixture fixture({{"content/units/tank.png", test::TestFiles::toText(test::TestFiles::pngImage(32, 32, 0xFFFFFFFFU))}, {"content/units/tank.prefab", R"({"dimension": 2, "name": "tank", "components": {"sprite2d": {"texture": "units/tank.png"}}, "children": [{"name": "turret", "x": 8}]})"}});
    // clang-format off
    fixture.runLua(R"(
        assets = require('haylen.assets')
        collections = require('haylen.collections')
        m = require('haylen.math')
        nodes2d = require('haylen.nodes2d')
        nodesWorld = require('haylen.nodes').newWorld()
        tree = nodes2d.tree(nodesWorld)
        hull = tree:add({name = 'hull', x = 100, y = 50, rotation = math.pi / 2, components = {sprite2d = {texture = 'units/tank.png'}}, data = {health = 3}})
        gun = hull:add({name = 'gun', x = 10, children = {{name = 'tip', x = 5, components = {text2d = {text = 'Bang'}}}}})
        tree:update()
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("local point = gun:toWorld(m.vec2(0, 0)) return string.format('%.1f %.1f', point.x, point.y)"), "100.0 60.0");
    EXPECT_EQ(fixture.lua("local tip = tree:find('hull/gun/tip') return tip.path .. ' ' .. tip:component('text2d'):get('text') .. ' ' .. tostring(tip.parent == gun)"), "hull/gun/tip Bang true");
    EXPECT_EQ(fixture.lua("return hull.data.health .. ' ' .. hull.childCount .. ' ' .. #tree:roots() .. ' ' .. tree.size .. ' ' .. tree.componentCount"), "3 1 1 3 2");
    EXPECT_EQ(fixture.lua("hull.x = 200 tree:update() return string.format('%.1f', gun:toWorld(m.vec2(0, 0)).x)"), "200.0");
    EXPECT_EQ(fixture.lua("gun:addTag('weapon') gun:addTag('weapon') return #gun.tags .. ' ' .. #tree:findTagged('weapon') .. ' ' .. tostring(gun:hasTag('weapon'))"), "1 1 true");
    EXPECT_EQ(fixture.lua("gun:removeTag('weapon') gun:removeTag('weapon') return #gun.tags .. ' ' .. #tree:findTagged('weapon')"), "0 0");
    EXPECT_EQ(fixture.lua("local spare = tree:add({name = 'spare'}) local key = spare.key local found = tree:findByKey(key) == spare spare:destroy() return tostring(found) .. ' ' .. tostring(tree:findByKey(key)) .. ' ' .. tostring(tree:findByKey(gun.key) == gun)"), "true nil true");

    // A prefab from the package instantiates with overrides, and a tank saves back to a description of 2D nodes.
    EXPECT_EQ(fixture.lua("local prefab = assets.load('units/tank.prefab') local tank = tree:instantiate(prefab, {overrides = {x = 40}}) return prefab.dimension .. ' ' .. tank.name .. ' ' .. tank.x .. ' ' .. tank:find('turret').x"), "2 tank 40.0 8.0");
    EXPECT_EQ(fixture.lua("local saved = tree:find('hull'):save() return saved.dimension .. ' ' .. saved.components.sprite2d.texture .. ' ' .. saved.children[1].name"), "2 units/tank.png gun");

    // An instance saves as its prefab with what changed, and what went stays away once a script loads the save.
    EXPECT_EQ(fixture.lua("local tank = tree:find('tank') tank:find('turret'):destroy() tank:removeComponent('sprite2d') local saved = tank:save() tank:destroy() local copy = tree:load(saved) local result = saved.prefab .. ' ' .. copy.prefab .. ' ' .. copy.x .. ' ' .. copy.childCount .. ' ' .. #copy:components() .. ' ' .. tostring(hull.prefab) copy:destroy() return result"), "units/tank.prefab units/tank.prefab 40.0 0 0 nil");

    // A save whose prefab lost a node loads without that change when the script asks to hear of it, and fails otherwise.
    EXPECT_EQ(fixture.lua("local lost local save = {dimension = 2, prefab = 'units/tank.prefab', name = 'old', nodes = {turret = {x = 6}, mast = {x = 1}}} local old = tree:load(save, {onMissing = function(missing) lost = missing end}) local result = old:find('turret').x .. ' ' .. lost.prefab .. ' ' .. lost.instance .. ' ' .. lost.path .. ' ' .. lost.changes.x .. ' ' .. tostring((pcall(tree.load, tree, save))) old:destroy() return result"), "6.0 units/tank.prefab old mast 1 false");
    EXPECT_EQ(fixture.lua("local copy = tree:load({dimension = 2, name = 'copy', children = {{name = 'part'}}}) return copy:find('part').path"), "copy/part");
    EXPECT_EQ(fixture.lua("local size = tree.size local ok = pcall(tree.load, tree, {dimension = 2, name = 'broken', children = {{name = 'part'}, {name = 'bad', components = {sprite2d = {texture = 'units/missing.png'}}}}}) return tostring(ok) .. ' ' .. tostring(tree.size == size)"), "false true");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(tree.load, tree, {dimension = 3, name = 'deep'}) return message:match('The description.*')"), "The description holds 3D nodes, and the tree holds 2D nodes.");

    // Destroyed listeners run before the nodes go, and the node handles turn invalid.
    // clang-format off
    EXPECT_EQ(fixture.lua(R"(
        local heard = {}
        local owner = {}
        gun:on('destroyed', function(node) heard[#heard + 1] = node.name end, {owner = owner})
        tree:find('hull/gun/tip'):on('destroyed', function(node) heard[#heard + 1] = node.name end)
        tree:on('destroyed', function(node) heard[#heard + 1] = 'tree:' .. node.name end, {owner = owner})
        hull:destroy()
        return table.concat(heard, ',') .. ' ' .. tostring(gun.valid) .. ' ' .. tree.size
    )"), "tree:tip,tip,tree:gun,gun,tree:hull false 2");
    // clang-format on
    EXPECT_EQ(fixture.lua("local ok, message = pcall(function() return gun.x end) return message:match('The node.*')"), "The node was destroyed.");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(tree.on, tree, 'added', function() end) return message:match('The .*')"), "The node tree has no event \"added\". Its only event is \"destroyed\".");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(tree.add, tree, {speed = 2}) return message:match('Unknown option.*')"), "Unknown option \"speed\".");
    EXPECT_EQ(fixture.lua("local size = tree.size local ok, message = pcall(tree.add, tree, {name = 'both', components = {sprite2d = {texture = 'units/tank.png'}, text2d = {text = 'Hi'}}}) return tostring(tree.size == size) .. ' ' .. message:match('The node.*')"), "true The node \"both\" holds a \"sprite2d\" component, and a node holds one component of the group \"drawable2d\".");

    // Many nodes move from a float buffer in one call, through a list of the tree that the call reads in place.
    // clang-format off
    EXPECT_EQ(fixture.lua(R"(
        local list = tree:newNodeList()
        for index = 1, 10 do list:add(tree:add({})) end
        local values = collections.newFloatBuffer(30)
        for index = 1, 10 do values[index * 3 - 2] = index values[index * 3 - 1] = -index end
        tree:writeTransforms(list, values)
        tree:update()
        local world = collections.newFloatBuffer(30)
        tree:readWorldTransforms(list, world)
        return world[28] .. ' ' .. world[29]
    )"), "10.0 -10.0");
    // clang-format on
    EXPECT_NE(fixture.lua("tree:newNodeList({nodes2d.tree(require('haylen.nodes').newWorld()):add({})})").find("This 2D node belongs to another 2D node tree."), std::string::npos);
    EXPECT_NE(fixture.lua("local other = nodes2d.tree(require('haylen.nodes').newWorld()) other:writeTransforms(tree:newNodeList(), collections.newFloatBuffer(3))").find("This list of nodes belongs to another 2D node tree."), std::string::npos);
    EXPECT_NE(fixture.lua("local gone = tree:add({}) gone:destroy() tree:newNodeList({gone})").find("The 2D node was destroyed."), std::string::npos);
}

// The data of a node lasts until every listener heard that it goes, and a listener that raises an error keeps the node with its data and its listeners.
TEST(Nodes2DTest, KeepsTheDataOfANodeUntilItsListenersHeardThatItGoes) {
    test::LuaFixture fixture;
    // clang-format off
    EXPECT_EQ(fixture.lua(R"(
        local tree = require('haylen.nodes2d').tree(require('haylen.nodes').newWorld())
        local crate = tree:add({name = 'crate', data = {coins = 3}})
        local heard, left = {}, setmetatable({}, {__mode = 'v'})
        local failing = crate:on('destroyed', function() error('Busy.') end)
        tree:on('destroyed', function(node) heard[#heard + 1] = 'tree ' .. node.data.coins end)
        crate:on('destroyed', function(node) heard[#heard + 1] = 'node ' .. node.data.coins left[1] = node.data end)
        local ended = pcall(crate.destroy, crate)
        local kept = crate.data.coins
        failing:disconnect()
        crate:destroy()
        collectgarbage()
        return tostring(ended) .. ' ' .. kept .. ' ' .. table.concat(heard, ',') .. ' ' .. tostring(crate.valid) .. ' ' .. tostring(left[1])
    )"), "false 3 tree 3,tree 3,node 3 false nil");
    // clang-format on
}

// A listener finds a child that joins with its data, its components and its children, hears nothing of a call that failed, and takes no child that its parent takes again for one that left.
TEST(Nodes2DTest, TellsOfAChildOnceItStandsWhole) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        tree = require('haylen.nodes2d').tree(require('haylen.nodes').newWorld())
        level = tree:add({name = 'level'})
        heard = {}
        level:on('childAdded', function(child)
            heard[#heard + 1] = child.name .. ' ' .. child.data.coins .. ' ' .. child:component('text2d'):get('text') .. ' ' .. child.childCount
        end)
        level:on('childRemoved', function(child) heard[#heard + 1] = child.name .. ' left' end)
        crate = {name = 'crate', data = {coins = 3}, components = {text2d = {text = 'Box'}}, children = {{name = 'lid'}}}
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("level:add(crate):reparent(level) return table.concat(heard, ',')"), "crate 3 Box 1");
    EXPECT_EQ(fixture.lua("local failed = pcall(level.add, level, {name = 'bad', components = {sprite2d = {texture = 'missing.png'}}}) return tostring(failed) .. ' ' .. level.childCount .. ' ' .. #heard"), "false 1 1");
    EXPECT_EQ(fixture.lua("level:on('childAdded', function() error('Full.') end) local failed = pcall(level.add, level, crate) return tostring(failed) .. ' ' .. level.childCount"), "false 1");
}

TEST(Nodes2DTest, DrawsTheComponentsThatCodeChanges) {
    test::LuaFixture fixture({{"content/units/tank.png", test::TestFiles::toText(test::TestFiles::pngImage(16, 16, 0xFFFFFFFFU))}, {"content/effects/spark.particles2d", R"({"texture": "../units/tank.png", "rate": 0, "bursts": [{"time": 0, "count": 4}], "cycle": "once", "duration": 0.1, "speed": 0})"}});
    // clang-format off
    fixture.runLua(R"(
        graphics = require('haylen.graphics')
        graphics2d = require('haylen.graphics2d')
        nodes2d = require('haylen.nodes2d')
        particles2d = require('haylen.particles2d')
        nodesWorld = require('haylen.nodes').newWorld()
        tree = nodes2d.tree(nodesWorld)
        near = tree:add({components = {sprite2d = {texture = 'units/tank.png'}}})
        far = tree:add({x = 1000000, components = {sprite2d = {texture = 'units/tank.png'}}})
        camera = graphics2d.newCamera()
        camera.anchor = 'topLeft'
        require('haylen.scene').push({
            render = function()
                graphics2d.beginWorld(camera)
                drawn, culled = tree:draw()
            end,
        })
    )");
    // clang-format on
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return drawn .. ' ' .. culled"), "1 1");

    // A sprite takes a texture made in code and the changes of a copy that code gives back.
    // clang-format off
    EXPECT_EQ(fixture.lua(R"(
        local sprite = near:component('sprite2d')
        graphics2d.setTexture(sprite, graphics.whiteTexture())
        local copy = graphics2d.sprite(sprite)
        copy.flipHorizontal = true
        graphics2d.setSprite(sprite, copy)
        return tostring(graphics2d.sprite(sprite).flipHorizontal)
    )"), "true");
    // clang-format on
    EXPECT_EQ(fixture.lua("label = tree:add({components = {text2d = {text = 'Score'}}}) graphics2d.setFont(label:component('text2d'), require('haylen.text').defaultFont()) return label:component('text2d'):get('text')"), "Score");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(graphics2d.setFont, near:component('sprite2d'), require('haylen.text').defaultFont()) return message:match('This call.*')"), "This call needs a component of the type \"text2d\".");

    // Particles play at their node from the emitter that code gives them, also those of a burst that comes before the first frame.
    fixture.runLua("sparks = tree:add({x = 300, components = {particles2d = {}}}) particles2d.setEmitter(sparks:component('particles2d'), {texture = graphics.whiteTexture(), rate = 600})");
    EXPECT_EQ(fixture.lua("local emitter = particles2d.emitter(sparks:component('particles2d')) emitter:burst(1) return emitter:positions()[1].x"), "300.0");
    fixture.frames(10);
    EXPECT_EQ(fixture.lua("return tostring(particles2d.emitter(sparks:component('particles2d')).count > 0)"), "true");

    // Endless particles far from every view hold still once they took their room, unless their component says that they run everywhere.
    // clang-format off
    fixture.runLua(R"(
        function smoke(values)
            local node = tree:add({x = 90000, components = {particles2d = values}})
            particles2d.setEmitter(node:component('particles2d'), {texture = graphics.whiteTexture(), rate = 600, lifetime = 0.2, speed = 100})
            return node:component('particles2d')
        end
        function place(component) return particles2d.emitter(component):positions()[1].x end
        resting, running = smoke({}), smoke({pauseOffscreen = false})
    )");
    // clang-format on
    fixture.frames(60);
    fixture.runLua("before = {place(resting), place(running)}");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return tostring(place(resting) == before[1]) .. ' ' .. tostring(place(running) == before[2])"), "true false");

    // A component plays the emitters of an effect that code gives it.
    fixture.runLua("flash = tree:add({components = {particles2d = {}}}) particles2d.setEffect(flash:component('particles2d'), require('haylen.assets').load('effects/spark.particles2d'))");
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return tostring(particles2d.system(flash:component('particles2d')).count > 0)"), "true");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

TEST(Nodes2DTest, TweensNodesNatively) {
    test::LuaFixture fixture;
    fixture.runLua("nodes2d = require('haylen.nodes2d') tween = require('haylen.tween') nodesWorld = require('haylen.nodes').newWorld() tree = nodes2d.tree(nodesWorld) node = tree:add({}) tween.to(node, 0.5, {x = 100, color = '#FF000000'})");
    fixture.frames(60);
    EXPECT_EQ(fixture.lua("return string.format('%.1f %.1f', node.x, node.color.r)"), "100.0 0.0");
}

} // namespace haylen::lua::nodes2d
