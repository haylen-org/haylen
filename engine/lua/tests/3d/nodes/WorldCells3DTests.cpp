#include <gtest/gtest.h>

#include "haylen/core/Engine.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::nodes3d {

// A scene of Lua whose cells load in its `load` hook and save what changed in its `unload` hook.
class WorldCells3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        // clang-format off
        fixture.runLua(R"(
            async = require('async')
            m = require('haylen.math')
            nodes3d = require('haylen.nodes3d')
            scene = require('haylen.scene')
            box = m.box3d(m.vec3(-10, 0, -10), m.vec3(10, 20, 10))
            told = {}

            City = {}
            City.__index = City

            function City:load()
                self.cells = nodes3d.newWorldCells(scene.world(self), {loadDistance = 50, owner = self})
                self.cells:add({name = 'harbor', prefab = 'harbor.prefab', bounds = box, overrides = self.saved})
                self.cells:add({name = 'ruin', prefab = 'ruin.prefab', bounds = box})
                self.cells:add({name = 'market', prefab = 'harbor.prefab', position = m.vec3(200, 0, 0), bounds = box})
                for _, state in ipairs({'loaded', 'unloading', 'unloaded', 'failed'}) do
                    self.cells:on(state, function(event) told[#told + 1] = event.name .. ' ' .. event.state .. (event.error and ' with a reason' or '') end, {owner = self})
                end
                self.cells:on('unloading', function(event) self.cells:saveOverrides(event.name) end, {owner = self})
                self.failures = self.cells:loadAsync(m.vec3(0, 0, 0), {owner = self}):await()
            end

            function City:unload()
                self.cells:update({}, 0)
                self.saved = self.cells:overrides('harbor')
            end

            city = setmetatable({}, City)
            scene.push({})
            scene.push(city)
        )");
        // clang-format on
    }

    test::LuaFixture fixture{{
        {"content/harbor.prefab", R"({"dimension": 3, "name": "harbor", "children": [{"name": "gate", "tags": ["gate"]}]})"},
        {"content/ruin.prefab", R"({"dimension": 3, "prefab": "lost.prefab"})"},
    }};
};

TEST_F(WorldCells3DTest, LoadsInASceneAndKeepsWhatChangedAsTheSceneUnloads) {
    ASSERT_TRUE(fixture.frameUntil([this] { return fixture.lua("return scene.state(city)") == "active"; }));
    EXPECT_EQ(fixture.lua("return #city.failures .. ' ' .. tostring(city.failures[1]:find('ruin: ', 1, true)) .. ' ' .. city.cells.progress .. ' ' .. city.cells:state('market') .. ' ' .. city.cells:count('loaded')"), "1 1 1.0 unloaded 1");

    fixture.runLua("cells = city.cells cells:node('harbor'):find('gate').x = 4 scene.pop()");
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("table.sort(told) return table.concat(told, ', ')"), "harbor loaded, harbor unloading, ruin failed with a reason, ruin unloaded");
    EXPECT_EQ(fixture.lua("return tostring(cells.destroyed) .. ' ' .. tostring(cells.root) .. ' ' .. city.saved.nodes.gate.position[1]"), "true nil 4.0");

    fixture.runLua("scene.push(city)");
    ASSERT_TRUE(fixture.frameUntil([this] { return fixture.lua("return scene.state(city)") == "active"; }));
    EXPECT_EQ(fixture.lua("return city.cells:node('harbor'):find('gate').x"), "4.0");

    // A promise of cells that end first is cancelled, and never stops the app.
    fixture.runLua("async.spawn(function() local _, _, failure = city.cells:loadAsync({m.vec3(200, 0, 0), m.vec3(0, 0, 0)}):await() code = failure.code end) city.cells:destroy()");
    ASSERT_TRUE(fixture.frameUntil([this] { return fixture.lua("return tostring(code)") != "nil"; }));
    EXPECT_EQ(fixture.lua("return code"), "cancelled");
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
}

// The cells load over frames by themselves, so the collector never ends them under a script that dropped them, and the end of their world does.
TEST_F(WorldCells3DTest, KeepsCellsWithoutAnOwnerUntilTheirWorldEnds) {
    // clang-format off
    fixture.runLua(R"(
        world = require('haylen.nodes').newWorld()
        tree = nodes3d.tree(world)
        function open(name)
            local cells = nodes3d.newWorldCells(world, {loadDistance = 50})
            cells:add({name = name, prefab = 'harbor.prefab', bounds = box})
            cells:update(m.vec3(0, 0, 0), 0)
            return cells
        end
        open('dropped')
        held = open('held')
        collectgarbage() collectgarbage()
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([this] { return fixture.lua("return #tree:findTagged('gate')") == "2"; }));

    fixture.runLua("world:destroy()");
    EXPECT_EQ(fixture.lua("return tostring(held.destroyed) .. ' ' .. held.cellCount"), "true 0");
}

} // namespace haylen::lua::nodes3d
