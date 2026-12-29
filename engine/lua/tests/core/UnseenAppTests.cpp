#include <gtest/gtest.h>

#include <string>

#include "haylen/core/Engine.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::core {

// The calls of an app that nobody sees, as on a dedicated server, which draws nothing once it loaded: every promise settles, those that need a picture at once with the code `unsupported`.
class UnseenAppTest : public ::testing::Test {
  protected:
    test::LuaFixture fixture{{}, nullptr, {.unseen = true}};
};

TEST_F(UnseenAppTest, SettlesEveryPromiseThatWaitsForAPictureElsewhere) {
    ASSERT_TRUE(fixture.frameUntil([this] { return fixture.engine().isFrameComplete(); }));
    // clang-format off
    fixture.runLua(R"(
        local m, graphics, graphics3d, lighting3d = require('haylen.math'), require('haylen.graphics'), require('haylen.graphics3d'), require('haylen.lighting3d')
        local async, scene = require('async'), require('haylen.scene')
        require('haylen.debug').startTrace({frames = 2})
        local world, camera = graphics3d.renderWorld(require('haylen.nodes').newWorld()), graphics3d.newCamera({position = m.vec3(0, 0, 3)})
        local box, paint = graphics3d.newMesh(graphics3d.primitives.box()), graphics3d.newMaterial()
        local instance = world:add({mesh = box, materials = {paint}})
        local target = graphics.newRenderTarget(4, 4)
        local calls = {
            {'captureScreen', function() return graphics.captureScreenAsync() end},
            {'capture', function() return graphics3d.captureAsync(world, camera, {width = 64, height = 64}) end},
            {'panorama', function() return graphics3d.capturePanoramaAsync(world, camera, {size = 8}) end},
            {'sky', function() return graphics3d.captureSkyAsync(world, camera, lighting3d.newEnvironment({sky = 'studio'}), {resolution = 4}) end},
            {'pick', function() return graphics3d.pickAsync(world, camera, 100, 100) end},
            {'impostor', function() return graphics3d.bakeImpostorAsync(box, {paint}, {views = 4, viewSize = 16}) end},
            {'lightmap', function() return graphics3d.bakeLightmapAsync(instance, nil, {width = 8, height = 8, samples = 16}) end},
            {'prepare', function() return graphics3d.prepareAsync(world, camera) end},
            {'quality', function() return graphics3d.setQualityAsync('low') end},
            {'readTarget', function() return graphics.readTargetAsync(target) end},
            {'readTargetLight', function() return graphics.readTargetLightAsync(target) end},
        }
        answers, waiting = {}, {}
        for index, call in ipairs(calls) do
            local name = call[1]
            waiting[name] = true
            async.spawn(function()
                local _, _, failure = call[2]():await()
                answers[index], waiting[name] = name .. ' ' .. (failure and failure.code or 'done'), nil
            end)
        end

        scene.push({load = function(self, context)
            context:preloadAsync({}):await()
        end, enter = function()
            entered = true
        end}, {effect = 'fade', duration = 0.1})
    )");
    // clang-format on

    fixture.frames(1);
    EXPECT_EQ(fixture.lua("local now = {} for index = 1, 9 do now[index] = tostring(answers[index]) end return table.concat(now, ', ')"), "captureScreen unsupported, capture unsupported, panorama unsupported, sky unsupported, pick unsupported, impostor unsupported, lightmap unsupported, prepare done, quality done");
    EXPECT_TRUE(fixture.frameUntil([this] { return fixture.lua("return tostring(next(waiting) == nil and entered and not require('haylen.scene').transitioning())") == "true"; }));
    EXPECT_EQ(fixture.lua("return table.concat({answers[10], answers[11]}, ', ')"), "readTarget done, readTargetLight done");
    EXPECT_EQ(fixture.lua("return tostring(require('haylen.debug').tracing())"), "false");
    EXPECT_EQ(fixture.lua("return tostring(require('haylen').drawing())"), "false");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

} // namespace haylen::lua::core
