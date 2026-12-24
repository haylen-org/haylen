#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <map>
#include <memory>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/2d/graphics/Camera2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/AppConfig.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Scene.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/debug/DebugDrawClient.hpp"
#include "haylen/debug/DebugPlugin.hpp"
#include "haylen/debug/DrawingDestination.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/platform/Event.hpp"
#include "support/DrawingScene.hpp"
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

    void press(haylen::input::Key key) {
        haylen::platform::Event event;
        event.type = haylen::platform::Event::Type::KeyDown;
        event.key = key;
        fixture.engine().handleEvent(event);
        fixture.frames(1);
    }

    // Draws a texture in a world canvas and another in a screen canvas every frame, and returns the number of quads the last frame drew.
    std::size_t drawFrame(const haylen::graphics::Texture& texture) {
        // clang-format off
        fixture.engine().getService<haylen::core::SceneManager>().replace(std::make_shared<test::DrawingScene>([texture](haylen::core::Engine& engine) {
            haylen::graphics2d::Camera2D camera;
            engine.getService<haylen::graphics2d::Renderer2D>().beginWorld(camera);
            engine.getService<haylen::graphics2d::Renderer2D>().draw({.texture = texture, .position = {10.0F, 10.0F}});
            engine.getService<haylen::graphics2d::Renderer2D>().beginScreen();
            engine.getService<haylen::graphics2d::Renderer2D>().draw({.texture = texture, .position = {40.0F, 40.0F}});
        }));
        // clang-format on
        fixture.frames(1);
        return fixture.engine().getService<haylen::graphics2d::Renderer2D>().getStats().sprites;
    }

    [[nodiscard]] static std::map<std::string, std::string> files() {
        const std::vector<std::uint8_t> image = test::TestFiles::pngImage(8, 8, 0xFFFFFFFFU);
        return {{"content/units/hero.png", std::string(image.begin(), image.end())}};
    }

    test::LuaFixture fixture{files()};
};

TEST_F(DebugDrawingTest, RunsTheDrawersOfTheDrawingsThatAreOnInEveryCanvas) {
    haylen::debug::DebugPlugin& plugin = getPlugin();
    std::vector<haylen::debug::DrawingDestination> kinds;
    haylen::core::Connection drawer = plugin.addDrawer("marks", [&kinds](const haylen::debug::DebugDrawClient& target) { kinds.push_back(target.getDestination()); });
    const haylen::graphics::Texture texture = fixture.engine().getGraphics().createTexture(haylen::graphics::Image(4, 4, haylen::math::Color::white()));

    static_cast<void>(drawFrame(texture));
    EXPECT_TRUE(kinds.empty());
    EXPECT_EQ(readDrawingNames(), (std::vector<std::string>{"audio", "bounds2d", "bounds3d", "cameras3d", "lights3d", "markers3d", "marks", "navigation2d", "navigation3d", "paths3d", "physics2d", "physics3d", "shadows3d", "skeletons3d"}));

    plugin.setDrawing("marks", true);
    static_cast<void>(drawFrame(texture));
    EXPECT_EQ(std::set(kinds.begin(), kinds.end()), (std::set{haylen::debug::DrawingDestination::World, haylen::debug::DrawingDestination::Screen}));
    EXPECT_EQ(plugin.getDrawings(), (std::vector<std::string>{"marks"}));

    // The key turns every drawing off while any is on, and then every drawing the engine and the app know.
    press(haylen::input::Key::F4);
    EXPECT_TRUE(plugin.getDrawings().empty());
    press(haylen::input::Key::F4);
    EXPECT_EQ(plugin.getDrawings(), readDrawingNames());
    plugin.setDrawKey(std::nullopt);
    press(haylen::input::Key::F4);
    EXPECT_EQ(plugin.getDrawings(), readDrawingNames());

    kinds.clear();
    drawer.disconnect();
    static_cast<void>(drawFrame(texture));
    EXPECT_TRUE(kinds.empty());
    EXPECT_EQ(readDrawingNames(), (std::vector<std::string>{"audio", "bounds2d", "bounds3d", "cameras3d", "lights3d", "markers3d", "navigation2d", "navigation3d", "paths3d", "physics2d", "physics3d", "shadows3d", "skeletons3d"}));
}

// A drawer whose owner ended draws no more and leaves after the next canvas, while a drawer without an owner stays until its connection ends.
TEST_F(DebugDrawingTest, ADrawerWhoseOwnerEndedLeavesAndOneWithoutAnOwnerStays) {
    haylen::debug::DebugPlugin& plugin = getPlugin();
    haylen::core::LifetimeSource owner;
    int owned = 0;
    int unowned = 0;
    const haylen::core::Connection ownedDrawer = plugin.addDrawer("marks", [&owned](const haylen::debug::DebugDrawClient&) { ++owned; }, owner.getLifetime());
    haylen::core::Connection unownedDrawer = plugin.addDrawer("marks", [&unowned](const haylen::debug::DebugDrawClient&) { ++unowned; });
    const haylen::graphics::Texture texture = fixture.engine().getGraphics().createTexture(haylen::graphics::Image(4, 4, haylen::math::Color::white()));
    const haylen::core::Connection routes = plugin.addDrawer("routes", [](const haylen::debug::DebugDrawClient&) {}, owner.getLifetime());
    plugin.setDrawing("marks", true);
    static_cast<void>(drawFrame(texture));
    EXPECT_GT(owned, 0);
    EXPECT_GT(unowned, 0);

    owner.end();
    const std::vector<std::string> names = readDrawingNames();
    EXPECT_EQ(std::ranges::find(names, "routes"), names.end());
    const int ownedBefore = owned;
    const int unownedBefore = unowned;
    static_cast<void>(drawFrame(texture));
    EXPECT_EQ(owned, ownedBefore);
    EXPECT_GT(unowned, unownedBefore);
    EXPECT_FALSE(ownedDrawer.isConnected());
    EXPECT_TRUE(unownedDrawer.isConnected());

    unownedDrawer.disconnect();
    EXPECT_EQ(readDrawingNames(), (std::vector<std::string>{"audio", "bounds2d", "bounds3d", "cameras3d", "lights3d", "markers3d", "navigation2d", "navigation3d", "paths3d", "physics2d", "physics3d", "shadows3d", "skeletons3d"}));
}

// The bounds outline every textured quad and name each sprite after the path of the texture the assets loaded it from.
TEST_F(DebugDrawingTest, OutlinesSpritesWithTheNamesOfTheirTextures) {
    const haylen::graphics::Texture texture = fixture.engine().getAssets().load<haylen::graphics::Texture>("texture", "units/hero.png");
    const std::size_t plain = drawFrame(texture);
    EXPECT_EQ(plain, 2U);

    getPlugin().setDrawing("bounds2d", true);
    const std::size_t outlined = drawFrame(texture);
    EXPECT_GT(outlined, plain + 2U * 4U + 2U * std::string("units/hero.png").size() / 2U);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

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
        debugging.addDrawer('marks', function() calls = calls + 1 end)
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
        connection = debugging.addDrawer('paths', function(kind)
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
    EXPECT_NE(fixture.lua("debugging.addDrawer('', function() end)").find("a drawing needs a name"), std::string::npos);
    EXPECT_NE(fixture.lua("debugging.addDrawer('x', function() end, {after = 1})").find("Unknown option \"after\""), std::string::npos);
}

TEST(DebugDrawingConfigTest, StartsWithTheDrawingsOfTheHaylenJson) {
    test::LuaFixture fixture({{"haylen.json", R"({"name": "Drawings", "identifier": "com.haylen.app.drawings", "debug": {"drawings": ["physics2d", "bounds2d"]}})"}});
    EXPECT_EQ(fixture.engine().getService<haylen::debug::DebugPlugin>().getDrawings(), (std::vector<std::string>{"bounds2d", "physics2d"}));
    EXPECT_THROW(static_cast<void>(haylen::core::AppConfig::fromJson(haylen::core::Json::parse(R"({"debug": {"drawings": [""]}})"))), std::invalid_argument);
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
    EXPECT_EQ(haylen::core::EnumNames<haylen::core::Scene::State>::name(scenes.at(2).getState()), "active");
    EXPECT_EQ(haylen::core::EnumNames<haylen::core::Scene::State>::fromName("covered"), haylen::core::Scene::State::Covered);
}

} // namespace haylen::lua::debug
