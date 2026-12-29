#include <gtest/gtest.h>

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/core/Scene.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/debug/DebugPlugin.hpp"
#include "support/LuaFixture.hpp"
#include "support/TestFiles.hpp"

namespace haylen::lua::debug {

class DebugDrawingTest : public ::testing::Test {
  protected:
    [[nodiscard]] haylen::debug::DebugPlugin& getPlugin() {
        return fixture.engine().getService<haylen::debug::DebugPlugin>();
    }

    [[nodiscard]] std::vector<std::string> readDrawingNames() {
        std::vector<std::string> names;
        getPlugin().readDrawingNames(names);
        return names;
    }

    [[nodiscard]] static std::map<std::string, std::string> files() {
        const std::vector<std::uint8_t> image = test::TestFiles::pngImage(8, 8, 0xFFFFFFFFU);
        return {{"content/units/hero.png", std::string(image.begin(), image.end())}};
    }

    test::LuaFixture fixture{files()};
};

// Physics worlds made from Lua draw in world canvases, whose units are theirs, and never in screen canvases.
TEST_F(DebugDrawingTest, DrawsThePhysicsWorldsOfLuaInWorldCanvases) {
    // clang-format off
    fixture.runLua(R"(
        physics2d = require('haylen.physics2d') graphics2d = require('haylen.graphics2d') scene = require('haylen.scene')
        nodesWorld = require('haylen.nodes').newWorld()
        world = physics2d.world(nodesWorld, {gravity = {0, 0}})
        crate = world:addBody({position = {100, 100}, shape = physics2d.newBox({40, 40})})
        scene.push({render = function()
            graphics2d.beginScreen()
            graphics2d.drawRect({0, 0, 10, 10}, '#FFFFFFFF')
        end})
    )");
    // clang-format on
    fixture.frames(1);
    const std::size_t screenOnly = fixture.engine().getService<haylen::graphics2d::Renderer2D>().getStats().vertices;
    getPlugin().setDrawing("physics2d", true);
    fixture.frames(1);
    EXPECT_EQ(fixture.engine().getService<haylen::graphics2d::Renderer2D>().getStats().vertices, screenOnly);

    // The outline of the crate is one closed stroke of five cross sections, at four vertices a section.
    fixture.runLua("scene.clear() camera = graphics2d.newCamera() scene.push({render = function() graphics2d.beginWorld(camera) graphics2d.drawRect({0, 0, 10, 10}, '#FFFFFFFF') end})");
    fixture.frames(2);
    EXPECT_GE(fixture.engine().getService<haylen::graphics2d::Renderer2D>().getStats().vertices, screenOnly + 20U);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// The world of an owner that ended is destroyed and leaves the physics drawing at once, even before the collector frees it, so the world of a scene that unloaded never steps or draws over the scene after it.
TEST_F(DebugDrawingTest, EndsTheWorldsOfOwnersThatEnded) {
    // clang-format off
    fixture.runLua(R"(
        physics2d = require('haylen.physics2d') graphics2d = require('haylen.graphics2d') scene = require('haylen.scene')
        camera = graphics2d.newCamera()
        render = function() graphics2d.beginWorld(camera) graphics2d.drawRect({0, 0, 10, 10}, '#FFFFFFFF') end
        scene.push({render = render})
        level = {render = render}
        world = physics2d.world(require('haylen.nodes').newWorld({owner = level}), {gravity = {0, 0}})
        crate = world:addBody({position = {100, 100}, shape = physics2d.newBox({40, 40})})
        scene.push(level)
    )");
    // clang-format on
    fixture.frames(1);
    getPlugin().setDrawing("physics2d", true);
    fixture.frames(1);
    const std::size_t drawn = fixture.engine().getService<haylen::graphics2d::Renderer2D>().getStats().vertices;

    fixture.runLua("scene.pop()");
    fixture.frames(2);
    EXPECT_LT(fixture.engine().getService<haylen::graphics2d::Renderer2D>().getStats().vertices, drawn);
    EXPECT_EQ(fixture.lua("return tostring(world.destroyed)"), "true");
    EXPECT_NE(fixture.lua("require('haylen.nodes').newWorld({owner = 3})").find("An owner must be a table or a userdata, not number."), std::string::npos);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// A world that `destroy` ended leaves the physics drawing at once while its owner lives on, so a test that builds its world again draws only the new one.
TEST_F(DebugDrawingTest, StopsDrawingAWorldOnceItIsDestroyed) {
    // clang-format off
    fixture.runLua(R"(
        physics2d = require('haylen.physics2d') graphics2d = require('haylen.graphics2d') scene = require('haylen.scene')
        camera = graphics2d.newCamera()
        level = {render = function() graphics2d.beginWorld(camera) graphics2d.drawRect({0, 0, 10, 10}, '#FFFFFFFF') end}
        world = physics2d.world(require('haylen.nodes').newWorld({owner = level}), {gravity = {0, 0}})
        crate = world:addBody({position = {100, 100}, shape = physics2d.newBox({40, 40})})
        scene.push(level)
    )");
    // clang-format on
    fixture.frames(1);
    getPlugin().setDrawing("physics2d", true);
    fixture.frames(1);
    const std::size_t drawn = fixture.engine().getService<haylen::graphics2d::Renderer2D>().getStats().vertices;

    fixture.runLua("world:destroy()");
    fixture.frames(1);
    EXPECT_LT(fixture.engine().getService<haylen::graphics2d::Renderer2D>().getStats().vertices, drawn);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// The debug drawings stay out of a canvas that turns them off, such as the canvas of the UI, whose units are not those of the worlds and the sprites of the app.
TEST_F(DebugDrawingTest, KeepsTheDrawingsOutOfCanvasesThatTurnThemOff) {
    // clang-format off
    fixture.runLua(R"(
        debugging = require('haylen.debug') graphics2d = require('haylen.graphics2d') scene = require('haylen.scene') ui = require('haylen.ui')
        camera = graphics2d.newCamera()
        calls = 0
        graphics2d.addDebugDrawer('marks', function() calls = calls + 1 end)
        debugging.setDrawing('marks', true)
        ui.mount(ui.column{ui.label{text = 'Score'}})
        scene.push({render = function()
            graphics2d.beginWorld(camera)
            graphics2d.drawRect({0, 0, 10, 10}, '#FFFFFFFF')
            graphics2d.beginWorld(camera, {debugDrawings = false})
            graphics2d.drawRect({0, 0, 10, 10}, '#FFFFFFFF')
        end})
    )");
    // clang-format on
    fixture.frames(2);
    fixture.runLua("calls = 0");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return calls"), "1");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

TEST_F(DebugDrawingTest, SwitchesDrawingsFromLua) {
    fixture.runLua("debugging = require('haylen.debug') graphics2d = require('haylen.graphics2d')");
    EXPECT_EQ(fixture.lua("return tostring(debugging.drawing('bounds2d')) .. ' ' .. #debugging.drawings() .. ' ' .. table.concat(debugging.drawingNames(), ',') .. ' ' .. debugging.drawKey()"), "false 0 audio,bounds2d,bounds3d,cameras3d,lights3d,markers3d,navigation2d,navigation3d,paths3d,physics2d,physics3d,shadows3d,skeletons3d f4");
    EXPECT_EQ(fixture.lua("debugging.setDrawing('bounds2d', true) return tostring(debugging.drawing('bounds2d')) .. ' ' .. debugging.drawings()[1]"), "true bounds2d");
    EXPECT_EQ(fixture.lua("debugging.setDrawing('bounds2d', false) debugging.setDrawing('paths', false) return tostring(debugging.drawing('bounds2d')) .. ' ' .. #debugging.drawings()"), "false 0");
    EXPECT_EQ(fixture.lua("debugging.setDrawKey('f6') local key = debugging.drawKey() debugging.setDrawKey(nil) return key .. ' ' .. tostring(debugging.drawKey())"), "f6 nil");

    // clang-format off
    fixture.runLua(R"(
        kinds = {}
        owner = {}
        connection = graphics2d.addDebugDrawer('paths', function(kind)
            kinds[#kinds + 1] = kind
            graphics2d.drawLine(0, 0, 10, 10, 1, '#FFFF0000')
        end, {owner = owner})
        debugging.setDrawing('paths', true)
        require('haylen.scene').push({render = function() graphics2d.beginScreen() end})
    )");
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return kinds[1] .. ' ' .. tostring(table.concat(debugging.drawingNames(), ' '):find('%f[%w]paths%f[%W]') ~= nil)"), "screen true");
    EXPECT_EQ(fixture.lua("connection:disconnect() return tostring(table.concat(debugging.drawingNames(), ' '):find('%f[%w]paths%f[%W]'))"), "nil");
    EXPECT_NE(fixture.lua("graphics2d.addDebugDrawer('', function() end)").find("a drawing needs a name"), std::string::npos);
    EXPECT_NE(fixture.lua("graphics2d.addDebugDrawer('x', function() end, {after = 1})").find("Unknown option \"after\""), std::string::npos);
}

// The overlay names every scene of the stack after its class, or after its own name, or calls it a scene.
TEST(DebugDrawingConfigTest, NamesScriptedScenesAfterTheirClass) {
    test::LuaFixture fixture;
    fixture.runLua("local haylen = require('haylen') local scene = require('haylen.scene') local Menu = haylen.class('Menu') scene.push(Menu()) scene.push({name = 'pause'}) scene.push({})");
    fixture.frames(1);
    const haylen::core::SceneManager& scenes = fixture.engine().getService<haylen::core::SceneManager>();
    ASSERT_EQ(scenes.size(), 3U);
    EXPECT_EQ(scenes.at(0).getName(), "Menu");
    EXPECT_EQ(scenes.at(1).getName(), "pause");
    EXPECT_EQ(scenes.at(2).getName(), "Scene");
}

} // namespace haylen::lua::debug
