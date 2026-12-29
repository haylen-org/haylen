#include <gtest/gtest.h>

#include "support/AllocationTracker.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::nodes3d {

TEST(Nodes3DTest, BuildsFindsAndPlacesNodesFromLua) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        m = require('haylen.math')
        nodes3d = require('haylen.nodes3d')
        round = function(value) return string.format('%.1f', math.floor(value * 10 + 0.5) / 10) end
        place = function(v) return round(v.x) .. ' ' .. round(v.y) .. ' ' .. round(v.z) end
        nodesWorld = require('haylen.nodes').newWorld()
        tree = nodes3d.tree(nodesWorld)
        tank = tree:add({name = 'tank', position = m.vec3(10, 0, -4), rotation = m.fromAxisAngle(m.up(), math.pi / 2), scale = m.vec3(2, 2, 2), tags = {'vehicle'}, data = {health = 3}})
        gun = tank:add({name = 'gun', position = m.vec3(1, 0, 0), children = {{name = 'tip', position = m.vec3(0, 0, -1), layers = 4, renderOrder = 2}}})
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return place(gun.worldPosition)"), "10.0 0.0 -6.0");
    EXPECT_EQ(fixture.lua("local tip = tree:find('tank/gun/tip') return tip.path .. ' ' .. tip.layers .. ' ' .. tip.renderOrder .. ' ' .. tostring(tip.parent == gun)"), "tank/gun/tip 4 2 true");
    EXPECT_EQ(fixture.lua("return tank.data.health .. ' ' .. tank.childCount .. ' ' .. #tree:roots() .. ' ' .. tree.size .. ' ' .. tank.tags[1]"), "3 1 1 3 vehicle");
    EXPECT_EQ(fixture.lua("tank.x = 20 return round(gun:toWorld(m.vec3(0, 0, 0)).x)"), "20.0");
    EXPECT_EQ(fixture.lua("return place(gun:toLocal(gun:toWorld(m.vec3(1, 2, 3))))"), "1.0 2.0 3.0");
    EXPECT_EQ(fixture.lua("return #tree:findTagged('vehicle') .. ' ' .. tostring(tank:hasTag('vehicle'))"), "1 true");
    EXPECT_EQ(fixture.lua("gun:addTag('weapon') gun:addTag('weapon') tank:removeTag('vehicle') tank:removeTag('vehicle') return #gun.tags .. ' ' .. #tree:findTagged('weapon') .. ' ' .. #tree:findTagged('vehicle') .. ' ' .. tostring(tank:hasTag('vehicle'))"), "1 1 0 false");
    EXPECT_EQ(fixture.lua("tank:addTag('vehicle') return tostring(tree:findByKey(gun.key) == gun) .. ' ' .. tostring(tree:findByKey(tree:add({name = 'gone'}).key) ~= nil)"), "true true");
    EXPECT_EQ(fixture.lua("local gone = tree:find('gone') local key = gone.key gone:destroy() return tostring(tree:findByKey(key))"), "nil");

    // Parts of the parent that a node does not inherit, a move that keeps the world place and a look at a target.
    EXPECT_EQ(fixture.lua("gun.inheritPosition = false local p = gun.worldPosition gun.inheritPosition = true return place(p)"), "1.0 0.0 0.0");
    EXPECT_EQ(fixture.lua("local before = gun.worldPosition gun:reparent(nil, {keepWorld = true}) return tostring(gun.parent) .. ' ' .. place(gun.worldPosition - before)"), "nil 0.0 0.0 0.0");
    EXPECT_EQ(fixture.lua("gun:lookAt(m.vec3(100, 0, -6)) return place(gun.worldMatrix:applyVector(m.forward()):normalized())"), "1.0 0.0 0.0");
    EXPECT_EQ(fixture.lua("gun.worldPosition = m.vec3(0, 5, 0) return round(gun.y)"), "5.0");

    // A clone copies the state and the data table of every node, and the copy of the table is a table of its own.
    EXPECT_EQ(fixture.lua("local copy = tank:clone() copy.data.health = 1 return copy.name .. ' ' .. copy.data.health .. ' ' .. tank.data.health .. ' ' .. tostring(copy ~= tank) .. ' ' .. #tree:findTagged('vehicle')"), "tank 1 3 true 2");
    EXPECT_EQ(fixture.lua("local copy = gun:clone({parent = tank}) return tostring(copy.parent == tank) .. ' ' .. copy.path"), "true tank/gun");

    // A prefab made in code builds under a node, and the node saves back to a description of 3D nodes.
    EXPECT_EQ(fixture.lua("local prefab = require('haylen.nodes').newPrefab({dimension = 3, name = 'crate', position = {1, 2, 3}}) local crate = tree:instantiate(prefab, {parent = tank}) local saved = crate:save() return prefab.dimension .. ' ' .. crate.path .. ' ' .. saved.dimension .. ' ' .. saved.position[2]"), "3 tank/crate 3 2.0");

    EXPECT_EQ(fixture.lua("local ok, message = pcall(tree.add, tree, {speed = 2}) return message:match('Unknown option.*')"), "Unknown option \"speed\".");
    EXPECT_NE(fixture.lua("tree.processMode = 'sometimes'").find("unknown value 'sometimes'"), std::string::npos);
    EXPECT_EQ(fixture.lua("local ok, message = pcall(function() tank:reparent(tank) end) return message:match('A node.*')"), "A node cannot move under itself or under one of its descendants.");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(tank.on, tank, 'moved', function() end) return message:match('The node .*')"), "The node has no event \"moved\". Its events are \"destroyed\", \"parentChanged\", \"childAdded\", \"childRemoved\" and \"enabledChanged\".");
}

TEST(Nodes3DTest, CallsListenersWithTheirOwnersAndRefusesGoneNodes) {
    test::LuaFixture fixture;
    // clang-format off
    EXPECT_EQ(fixture.lua(R"(
        local nodes3d = require('haylen.nodes3d')
        local world = require('haylen.nodes').newWorld()
        local tree = nodes3d.tree(world)
        local root = tree:add({name = 'root'})
        local other = tree:add({name = 'other'})
        local child = root:add({name = 'child'})
        local leaf = child:add({name = 'leaf', data = {coins = 2}})
        local heard = {}
        local owner = {}
        for _, event in ipairs({'parentChanged', 'childAdded', 'childRemoved', 'enabledChanged', 'destroyed'}) do
            for _, node in ipairs({root, other, child, leaf}) do
                node:on(event, function(subject) heard[#heard + 1] = node.name .. ' ' .. event .. ' ' .. subject.name end, {owner = owner})
            end
        end
        child:reparent(other)
        other.enabled = false
        local coins = leaf.data.coins
        child:destroy()
        local ok, message = pcall(function() return leaf.x end)
        return table.concat(heard, ',') .. ' | ' .. coins .. ' ' .. tostring(leaf.valid) .. ' ' .. message:match('The node.*') .. ' ' .. tree.size
    )"), "child parentChanged child,root childRemoved child,other childAdded child,other enabledChanged other,child enabledChanged child,leaf enabledChanged leaf,child childRemoved leaf,leaf destroyed leaf,other childRemoved child,child destroyed child | 2 false The node was destroyed. 2");
    // clang-format on
}

// The script that writes a value that no node can hold gets the error at its own line, with the node, the property and the value.
TEST(Nodes3DTest, RefusesAValueThatNoNodeHoldsAtTheLineThatWritesIt) {
    test::LuaFixture fixture;
    // clang-format off
    EXPECT_EQ(fixture.lua(R"(
        local tree = require('haylen.nodes3d').tree(require('haylen.nodes').newWorld())
        local car = tree:add({name = 'car'})
        local grow = load('local car = ...\ncar.scale = {1, 2, math.huge}', '=garage.lua')
        local ok, message = pcall(grow, car)
        return message .. ' ' .. car.scale.z
    )"), "garage.lua:2: The property \"scale\" of the node \"car\" takes finite numbers, while it was given (1, 2, inf). 1.0");
    // clang-format on
}

// A listener ends with its owner, so the nodes and the tree call none of the listeners of an owner that ended.
TEST(Nodes3DTest, CallsNoListenerOfAnOwnerThatEnded) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        tree = require('haylen.nodes3d').tree(require('haylen.nodes').newWorld())
        root = tree:add({name = 'root'})
        heard, owner, keeper = {}, {}, {}
        root:on('childAdded', function(child) heard[#heard + 1] = 'ended ' .. child.name end, {owner = owner})
        tree:on('destroyed', function(node) heard[#heard + 1] = 'ended ' .. node.name end, {owner = owner})
        root:on('childAdded', function(child) heard[#heard + 1] = 'kept ' .. child.name end, {owner = keeper})
    )");
    // clang-format on
    fixture.runLua("owner = nil collectgarbage() collectgarbage()");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("root:add({name = 'leaf'}):destroy() return table.concat(heard, ',')"), "kept leaf");
}

TEST(Nodes3DTest, MovesManyNodesInOneCall) {
    test::LuaFixture fixture;
    // clang-format off
    EXPECT_EQ(fixture.lua(R"(
        local collections = require('haylen.collections')
        local m = require('haylen.math')
        local nodes3d = require('haylen.nodes3d')
        local world = require('haylen.nodes').newWorld()
        local tree = nodes3d.tree(world)
        local parent = tree:add({position = m.vec3(0, 10, 0)})
        local list = tree:newNodeList()
        for index = 1, 10 do list:add(parent:add({})) end
        local values = collections.newFloatBuffer(71)
        for index = 1, 10 do
            values[index * 7 - 5] = index
            values[index * 7 + 1] = 1
        end
        tree:writeTransforms(list, values, 2)
        tree:update()
        local world = collections.newFloatBuffer(70)
        tree:readWorldTransforms(list, world)
        local ok, message = pcall(tree.readWorldTransforms, tree, list, collections.newFloatBuffer(69))
        return world[64] .. ' ' .. world[65] .. ' ' .. world[70] .. ' ' .. tree.updatedCount .. ' ' .. message:match('The transforms.*')
    )"), "10.0 10.0 1.0 11 The transforms of 3D nodes take seven floats for each node.");
    // clang-format on
}

// A frame moves ten thousand nodes from a float buffer and reads them back in two calls of Lua, which walk a list of the tree in place and allocate nothing.
TEST(Nodes3DTest, MovesTenThousandNodesInFramesThatAllocateNothing) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        local collections = require('haylen.collections')
        tree = require('haylen.nodes3d').tree(require('haylen.nodes').newWorld())
        flock = tree:newNodeList()
        for index = 1, 10000 do
            flock:add(tree:add({}))
        end
        places = collections.newFloatBuffer(#flock * 7)
        worlds = collections.newFloatBuffer(#flock * 7)
        for index = 1, #flock do
            places[index * 7 - 6] = index
            places[index * 7] = 1
        end
        require('haylen.scene').push({update = function()
            tree:writeTransforms(flock, places)
            tree:readWorldTransforms(flock, worlds)
        end})
    )");
    // clang-format on

    fixture.frames(3);
    const test::AllocationTracker tracker;
    fixture.frames(10);
    EXPECT_EQ(tracker.getTotal(), 0U);
    EXPECT_EQ(fixture.lua("return worlds[69994] .. ' ' .. worlds[70000]"), "10000.0 1.0");
}

TEST(Nodes3DTest, TweensNodesNatively) {
    test::LuaFixture fixture;
    fixture.runLua("m = require('haylen.math') nodes3d = require('haylen.nodes3d') tween = require('haylen.tween') nodesWorld = require('haylen.nodes').newWorld() tree = nodes3d.tree(nodesWorld) node = tree:add({}) tween.to(node, 0.5, {x = 100, rotation = m.fromAxisAngle(m.up(), math.pi / 2)})");
    fixture.frames(60);
    EXPECT_EQ(fixture.lua("local r = node.worldRotation return string.format('%.1f %.3f %.3f', node.x, r.y, r.w)"), "100.0 0.707 0.707");
}

// A tree joins the snapshots as a part, so a restore brings back the nodes that went with their keys, tags and components and takes away the nodes that came, whose keys the steps that play again give out once more.
TEST(Nodes3DTest, JoinsTheSnapshotsAsAPartThatRollsBackItsNodes) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        m = require('haylen.math')
        nodes = require('haylen.nodes')
        nodes3d = require('haylen.nodes3d')
        snapshots = require('haylen.snapshots')
        nodes.addComponentType({name = 'drift', dimensions = {3}, phases = {'update'}, properties = {speed = 1}, run = function() end})
        nodesWorld = nodes.newWorld()
        tree = nodes3d.tree(nodesWorld)
        base = tree:add({name = 'base'})
        crate = tree:add({name = 'crate', tags = {'loot'}})
        crate:addComponent('drift', {speed = 4})
        snapshots.add('nodes', tree)
        saved = snapshots.save(0)
        made = base:add({name = 'made'})
        madeKey = made.key
        crate:destroy()
        base.position = m.vec3(1, 2, 3)
        snapshots.restore(0)
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return tostring(crate.valid) .. ' ' .. tostring(made.valid) .. ' ' .. base.position.x .. ' ' .. crate:component('drift'):get('speed') .. ' ' .. tostring(crate:hasTag('loot')) .. ' ' .. tostring(snapshots.save(0) == saved)"), "true false 0.0 4.0 true true");
    EXPECT_EQ(fixture.lua("local again = base:add({name = 'made'}) return tostring(again.key == madeKey) .. ' ' .. tree.size"), "true 3");
}

TEST(Nodes3DTest, RollsBackTheDataTablesOfItsNodesThroughTheSnapshots) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        nodes3d = require('haylen.nodes3d')
        snapshots = require('haylen.snapshots')
        nodesWorld = require('haylen.nodes').newWorld()
        tree = nodes3d.tree(nodesWorld)
        base = tree:add({name = 'base', data = {health = 10}})
        crate = tree:add({name = 'crate'})
        crate.data.coins = 3
        crate.data.bag = {gem = 1}
        held = base.data
        snapshots.add('nodes', tree)
        saved = snapshots.save(0)
        held.health = 2
        held.poisoned = true
        crate:destroy()
        snapshots.restore(0)
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return tostring(rawequal(base.data, held)) .. ' ' .. held.health .. ' ' .. tostring(held.poisoned) .. ' ' .. crate.data.coins .. ' ' .. crate.data.bag.gem .. ' ' .. tostring(snapshots.save(0) == saved)"), "true 10 nil 3 1 true");
}

TEST(Nodes3DTest, MovesTheOriginOfATreeWithItsPhysicsWorld) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        m = require('haylen.math')
        events = require('haylen.events')
        physics3d = require('haylen.physics3d')
        nodesWorld = require('haylen.nodes').newWorld()
        tree = require('haylen.nodes3d').tree(nodesWorld)
        world = physics3d.world(nodesWorld, {gravity = {0, 0, 0}})
        ball = world:addBody({shape = physics3d.newSphere(0.5), position = {2000, 2, 500}, linearVelocity = {3, 0, 0}})
        ship = tree:add({position = {2000, 0, 500}})
        heard = {}
        events.on('originShifted', function(event) heard[#heard + 1] = event end)
        tree:shiftOrigin(m.dvec3(1920, 0, 512))
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return string.format('%s %.1f %.1f %.1f %.1f', tostring(tree.origin), ship.x, ship.z, ball.x, ball.linearVelocity.x)"), "DVec3(1920.0, 0.0, 512.0) 80.0 -12.0 80.0 3.0");
    EXPECT_EQ(fixture.lua("local event = heard[1] return #heard .. ' ' .. tostring(event.tree == tree.key) .. ' ' .. tostring(event.origin == tree.origin) .. ' ' .. event.offset.x .. ' ' .. tostring(event.restored)"), "1 true true 1920.0 false");
    EXPECT_EQ(fixture.lua("return tostring(tree:toGlobal(ship.worldPosition)) .. ' ' .. tostring(tree:toLocal({2000, 0, 500}) == ship.worldPosition)"), "DVec3(2000.0, 0.0, 500.0) true");

    fixture.runLua("tree:followOrigin(ship, {distance = 100, step = 50}) ship.x = 130");
    fixture.frames(3);
    EXPECT_EQ(fixture.lua("return tree.origin.x .. ' ' .. ship.x .. ' ' .. #heard"), "2070.0 -20.0 2");
    fixture.runLua("tree:followOrigin(nil) ship.x = 500");
    fixture.frames(3);
    EXPECT_EQ(fixture.lua("return ship.x .. ' ' .. #heard"), "500.0 2");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(tree.shiftOrigin, tree, {0 / 0, 0, 0}) return message:match('The offset.*')"), "The offset of the origin of a 3D node tree must be a vector of three finite numbers.");
}

} // namespace haylen::lua::nodes3d
