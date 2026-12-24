#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::nodes {

// The world of a Lua scene holds its trees and the physics worlds of its plugins from its load until it unloads, and a world that a script makes ends with its owner.
class WorldTest : public ::testing::Test {
  protected:
    void SetUp() override {
        // clang-format off
        fixture.runLua(R"(
            nodes = require('haylen.nodes')
            nodes2d = require('haylen.nodes2d')
            physics2d = require('haylen.physics2d')
            physics3d = require('haylen.physics3d')
            scene = require('haylen.scene')
            Level = {}
            function Level.new()
                return {load = Level.load}
            end
            function Level.load(self)
                self.world = scene.world(self)
                self.physics = physics2d.world(self.world, {gravity = {0, 0}})
                self.tree = nodes2d.tree(self.world)
                self.crate = self.tree:add({name = 'crate'})
                self.body = self.crate:addComponent('body2d')
            end
        )");
        // clang-format on
    }

    test::LuaFixture fixture;
};

TEST_F(WorldTest, LoadsEntersPausesExitsAndUnloadsWithItsScene) {
    fixture.runLua("level = Level.new() scene.push(level)");
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return tostring(scene.world(level) == level.world) .. ' ' .. tostring(level.world.paused) .. ' ' .. tostring(level.world.destroyed)"), "true false false");
    EXPECT_EQ(fixture.lua("return tostring(rawequal(physics2d.world(level.world), level.physics)) .. ' ' .. tostring(rawequal(nodes2d.tree(level.world), level.tree)) .. ' ' .. level.physics.bodyCount"), "true true 1");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(physics2d.world, level.world, {gravity = {0, 10}}) return message:match('The world.*')"), "The world already has a 2D physics world. Destroy it with \"destroy\" before you give the world one with other options.");

    // A scene that covers it pauses its world and keeps a world of its own, which it takes along as it leaves.
    fixture.runLua("cover = Level.new() scene.push(cover)");
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return tostring(level.world.paused) .. ' ' .. tostring(cover.world == level.world) .. ' ' .. tostring(rawequal(cover.physics, level.physics))"), "true false false");
    fixture.runLua("scene.pop()");
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return tostring(level.world.paused) .. ' ' .. tostring(cover.world.destroyed) .. ' ' .. tostring(cover.physics.destroyed) .. ' ' .. level.physics.bodyCount"), "false true true 1");

    // Once the scene unloaded, its world, its nodes and its physics world are gone, and the scene has no world until it loads again.
    fixture.runLua("scene.pop()");
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return tostring(level.world.destroyed) .. ' ' .. tostring(level.physics.destroyed) .. ' ' .. tostring(level.crate.valid) .. ' ' .. tostring(level.body.valid)"), "true true false false");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(scene.world, level) return message:match('The table.*')"), "The table is no scene that loads or runs, so it has no world. Call \"scene.world\" from the hooks of a scene, from its load until it unloads.");
    EXPECT_EQ(fixture.lua("local waiting = Level.new() scene.push(waiting) local ok, message = pcall(scene.world, waiting) return message:match('The table is no scene')"), "The table is no scene");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(nodes2d.tree, level.world) return message:match('The world.*')"), "The world is destroyed, so it holds no trees or parts anymore. Use the world of the scene that runs, or make a new one with \"nodes.newWorld\".");
}

TEST_F(WorldTest, KeepsThePhysicsWorldsOfStackedScenesApart) {
    fixture.runLua("below = Level.new() scene.push(below)");
    fixture.frames(2);
    fixture.runLua("above = Level.new() scene.push(above)");
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return tostring(rawequal(below.physics, above.physics)) .. ' ' .. below.physics.bodyCount .. ' ' .. above.physics.bodyCount"), "false 1 1");

    fixture.runLua("above.physics:addBody({position = {0, 0}})");
    EXPECT_EQ(fixture.lua("return below.physics.bodyCount .. ' ' .. above.physics.bodyCount"), "1 2");

    fixture.runLua("scene.pop()");
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return tostring(above.physics.destroyed) .. ' ' .. tostring(below.physics.destroyed) .. ' ' .. below.physics.bodyCount"), "true false 1");
}

// A scene of 3D takes its nodes with their components, its physics world, its instances and its animators along as it unloads.
TEST_F(WorldTest, TakesEverythingOf3DAlongWithItsScene) {
    // clang-format off
    fixture.runLua(R"(
        m = require('haylen.math')
        animation3d = require('haylen.animation3d')
        graphics3d = require('haylen.graphics3d')
        nodes3d = require('haylen.nodes3d')
        Stage = {}
        function Stage.new()
            return {load = Stage.load}
        end
        function Stage.load(self)
            self.world = scene.world(self)
            self.physics = physics3d.world(self.world)
            self.render = graphics3d.renderWorld(self.world)
            self.crate = nodes3d.tree(self.world):add({name = 'crate'})
            self.body = self.crate:addComponent('body3d', {shape = 'box', size = m.vec3(1, 1, 1)})
            self.animator = animation3d.animator(self.crate:addComponent('animator3d'))
            self.mesh = self.crate:addComponent('mesh3d')
            local triangle = graphics3d.newMesh({positions = {m.vec3(-1, -1, 0), m.vec3(1, -1, 0), m.vec3(0, 1, 0)}, indices = {1, 2, 3}})
            graphics3d.setMesh(self.mesh, triangle, {graphics3d.newMaterial()})
        end
        stage = Stage.new()
        scene.push(stage)
    )");
    // clang-format on
    fixture.frames(4);
    EXPECT_EQ(fixture.lua("return stage.render.size .. ' ' .. stage.physics.bodyCount .. ' ' .. tostring(stage.animator.valid) .. ' ' .. tostring(stage.crate.valid)"), "1 1 true true");

    fixture.runLua("scene.pop()");
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return tostring(stage.world.destroyed) .. ' ' .. tostring(stage.physics.destroyed) .. ' ' .. stage.render.size"), "true true 0");
    EXPECT_EQ(fixture.lua("return tostring(stage.crate.valid) .. ' ' .. tostring(stage.body.valid) .. ' ' .. tostring(stage.mesh.valid) .. ' ' .. tostring(stage.animator.valid)"), "false false false false");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(graphics3d.renderWorld, stage.world) return message:match('The world is destroyed')"), "The world is destroyed");
}

// The save of a player loads over frames without the changes whose nodes an update of the app took away, which the script hears of, and a build that the script cancels leaves no node.
TEST_F(WorldTest, BuildsPrefabsOverFramesAndTellsOfTheNodesTheyLost) {
    const std::string tank = R"({"dimension": 2, "name": "tank", "children": [{"name": "hull"}, {"name": "turret"}]})";
    fixture.package().setFile("content/tank.prefab", {tank.begin(), tank.end()});
    // clang-format off
    fixture.runLua(R"(
        async = require('async')
        nodes.setBuildBudget(0)
        world = nodes.newWorld()
        tree = nodes2d.tree(world)
        lost = {}
        save = {dimension = 2, prefab = 'tank.prefab', name = 'mine', nodes = {hull = {x = 4}, mast = {x = 1}, flag = false}}
        function report(missing)
            lost[#lost + 1] = missing.instance .. ' ' .. missing.path .. ' ' .. (missing.changes and missing.changes.x or 'gone')
        end
        async.spawn(function()
            local tank = tree:instantiateAsync(nodes.newPrefab(save), {onMissing = report}):await()
            built = tank.name .. ' ' .. tank:find('hull').x .. ' ' .. tostring(tank.enabled) .. ' ' .. table.concat(lost, ',')
        end)
        size = tree.size
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([this] { return fixture.lua("return tostring(built)") != "nil"; }));
    EXPECT_EQ(fixture.lua("return size .. ' ' .. built .. ' ' .. nodes.buildBudget()"), "0 mine 4.0 true mine flag gone,mine mast 1 0.0");

    fixture.runLua("owner = {} async.spawn(function() local root, message, failure = world:instantiateAsync(nodes.newPrefab(save), {owner = owner, onMissing = report}):await() ended = tostring(root) .. ' ' .. failure.code end)");
    ASSERT_TRUE(fixture.frameUntil([this] { return fixture.lua("return tostring(tree.size > 3)") == "true"; }));
    fixture.runLua("owner = nil collectgarbage() collectgarbage()");
    ASSERT_TRUE(fixture.frameUntil([this] { return fixture.lua("return tostring(ended)") != "nil"; }));
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return ended .. ' ' .. tree.size"), "nil cancelled 3");
}

// A world that a script makes builds prefabs in the tree of their dimension, holds a physics world of each dimension, and its owner destroys it as it ends.
TEST_F(WorldTest, EndsTheWorldsThatScriptsMakeWithTheirOwner) {
    // clang-format off
    fixture.runLua(R"(
        owner = {}
        world = nodes.newWorld({owner = owner})
        crate = world:instantiate(nodes.newPrefab({dimension = 2, name = 'crate'}), {overrides = {name = 'box'}})
        flat = physics2d.world(world)
        deep = physics3d.world(world)
        free = nodes.newWorld()
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return crate.name .. ' ' .. nodes2d.tree(world).size .. ' ' .. tostring(rawequal(physics2d.world(world), flat))"), "box 1 true");
    EXPECT_EQ(fixture.lua("return tostring(world == free) .. ' ' .. tostring(free.destroyed)"), "false false");

    fixture.runLua("owner = nil collectgarbage() collectgarbage()");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return tostring(world.destroyed) .. ' ' .. tostring(flat.destroyed) .. ' ' .. tostring(deep.destroyed) .. ' ' .. tostring(crate.valid) .. ' ' .. tostring(free.destroyed)"), "true true true false false");

    // A physics world that is destroyed leaves the world free to make another one.
    fixture.runLua("first = physics2d.world(free) first:destroy() second = physics2d.world(free, {gravity = {0, 0}})");
    EXPECT_EQ(fixture.lua("return tostring(first.destroyed) .. ' ' .. tostring(second.destroyed) .. ' ' .. tostring(rawequal(first, second))"), "true false false");
}

// A script often keeps only what it took from a world, such as its tree, and the collector then never ends the world under it.
TEST_F(WorldTest, KeepsAWorldWithoutAnOwnerUntilItIsDestroyed) {
    fixture.runLua("tree = nodes2d.tree(nodes.newWorld()) crate = tree:add({name = 'crate'}) bodies = physics2d.world(nodes.newWorld()) held = nodes.newWorld() preview = nodes2d.tree(held):add({name = 'preview'})");
    fixture.runLua("collectgarbage() collectgarbage()");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return tostring(crate.valid) .. ' ' .. tree.size .. ' ' .. tostring(bodies.destroyed)"), "true 1 false");

    fixture.runLua("held:destroy()");
    EXPECT_EQ(fixture.lua("return tostring(held.destroyed) .. ' ' .. tostring(preview.valid) .. ' ' .. tostring(crate.valid)"), "true false true");
}

// A scene table that owns a world it made before it was pushed keeps it while it runs and ends it as it unloads, whether a pop or a replace takes it off the stack, while scripts still hold the table.
TEST_F(WorldTest, EndsTheWorldsOfASceneTableAsTheSceneUnloads) {
    // clang-format off
    fixture.runLua(R"(
        Stage = {}
        function Stage.new()
            local self = {}
            self.place = nodes.newWorld({owner = self})
            self.physics = physics2d.world(self.place)
            return self
        end
        first = Stage.new()
        scene.push(first)
    )");
    // clang-format on
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return tostring(first.place.destroyed) .. ' ' .. tostring(first.physics.destroyed)"), "false false");

    fixture.runLua("second = Stage.new() scene.replace(second)");
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return tostring(first.place.destroyed) .. ' ' .. tostring(first.physics.destroyed) .. ' ' .. tostring(second.place.destroyed)"), "true true false");

    fixture.runLua("scene.pop()");
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return tostring(second.place.destroyed) .. ' ' .. tostring(second.physics.destroyed)"), "true true");
}

} // namespace haylen::lua::nodes
