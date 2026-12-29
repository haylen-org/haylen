#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "gpu/NullDevice.hpp"
#include "haylen/core/Engine.hpp"
#include "support/GltfFiles.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::graphics3d {

// A scene of 3D in Lua whose `load` reads the models of its level behind a loading view, places them in the world of the scene and draws them, until the test lets the load end.
class Scene3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        ASSERT_TRUE(fixture.readShaders3D());
        // clang-format off
        fixture.runLua(R"(
            async = require('async')
            graphics3d = require('haylen.graphics3d')
            m = require('haylen.math')
            nodes = require('haylen.nodes')
            scene = require('haylen.scene')
            require('haylen.assets').defineGroup('level', {'cube.glb', 'hierarchy.glb'})

            Level = {}
            Level.__index = Level
            Level.prefab = nodes.newPrefab({dimension = 3, name = 'level', children = {{prefab = 'cube.glb', name = 'crate'}, {prefab = 'hierarchy.glb', name = 'family', position = {2, 0, 0}}}})

            function Level.new()
                local self = setmetatable({hooks = {}}, Level)
                self.placed, self.place = async.deferred()
                return self
            end

            function Level:load(context)
                context:progress(0, 'Reading the models')
                context:preloadAsync('level'):await()
                context:progress(0.5, 'Placing the models')
                self.world = scene.world(self)
                self.view = graphics3d.renderWorld(self.world)
                self.camera = graphics3d.newCamera({position = m.vec3(0, 1, 6)})
                self.root = self.world:instantiateAsync(Level.prefab, {owner = self}):await()
                self.placed:await()
            end

            function Level:render()
                graphics3d.render(self.view, self.camera)
            end

            for _, hook in ipairs({'enter', 'covered', 'uncovered', 'exit', 'unload'}) do
                Level[hook] = function(self) self.hooks[#self.hooks + 1] = hook end
            end

            screen = {update = function(self, dt, progress) self.progress, self.message = progress.value, progress.message end}
            menu = {}
            scene.push(menu)
        )");
        // clang-format on
        fixture.frames(1);
    }

    // Whether the last frame drew a view of 3D.
    [[nodiscard]] bool drawsView() {
        const std::vector<gpu::NullDevice::PassRecord>& passes = fixture.device().getGpu().getLastFrame().passes;
        return std::ranges::any_of(passes, [](const gpu::NullDevice::PassRecord& pass) { return pass.groups.starts_with("haylen-view3d"); });
    }

    test::LuaFixture fixture{test::GltfFiles::getPackageFiles()};
};

TEST_F(Scene3DTest, LoadsItsModelsBehindALoadingViewAndEndsWithItsWorld) {
    fixture.runLua("level = Level.new() scene.push(level, {loading = screen, loadingDelay = 0, loadingFadeOut = 0})");
    ASSERT_TRUE(fixture.frameUntil([this] { return fixture.lua("return tostring(level.root ~= nil)") == "true"; }));
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return screen.progress .. ' ' .. screen.message .. ' ' .. scene.state(level)"), "0.75 Placing the models loading");
    EXPECT_FALSE(drawsView());

    fixture.runLua("level.place()");
    ASSERT_TRUE(fixture.frameUntil([this] { return fixture.lua("return scene.state(level)") == "active" && drawsView(); }));
    EXPECT_EQ(fixture.lua("return tostring(level.root:find('crate').valid) .. ' ' .. level.root:find('family/Root').worldPosition.x"), "true 3.0");

    // A scene that covers it keeps its world and draws nothing of it, and the level draws again once it is back.
    fixture.runLua("scene.push({})");
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return tostring(level.world.paused) .. ' ' .. tostring(level.root.valid)"), "true true");
    EXPECT_FALSE(drawsView());
    fixture.runLua("scene.pop()");
    fixture.frames(2);
    EXPECT_TRUE(drawsView());

    fixture.runLua("scene.pop()");
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return tostring(level.world.destroyed) .. ' ' .. tostring(level.root.valid) .. ' ' .. table.concat(level.hooks, ' ')"), "true false enter covered uncovered exit unload");
    EXPECT_FALSE(drawsView());
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
}

// A load that the app gives up while its models stand already takes them away with its world, and the scene loads again later.
TEST_F(Scene3DTest, LeavesNothingOfALoadThatEndsEarly) {
    fixture.runLua("level = Level.new() cancellation = require('haylen').newCancellation() async.spawn(function() local _, _, failure = scene.preloadAsync(level, {cancel = cancellation}):await() code = failure.code end)");
    ASSERT_TRUE(fixture.frameUntil([this] { return fixture.lua("return tostring(level.root ~= nil)") == "true"; }));
    fixture.runLua("cancellation:cancel()");
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return code .. ' ' .. tostring(level.world.destroyed) .. ' ' .. tostring(level.root.valid) .. ' ' .. table.concat(level.hooks, ' ')"), "cancelled true false unload");

    fixture.runLua("first = level.world level.place() scene.push(level)");
    ASSERT_TRUE(fixture.frameUntil([this] { return fixture.lua("return tostring(scene.state(level))") == "active" && drawsView(); }));
    EXPECT_EQ(fixture.lua("return tostring(first == level.world) .. ' ' .. tostring(level.root.valid)"), "false true");
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
}

} // namespace haylen::lua::graphics3d
