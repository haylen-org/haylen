#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <map>
#include <memory>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/2d/graphics/Camera2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/AppConfig.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/debug/DebugDrawClient.hpp"
#include "haylen/debug/DebugPlugin.hpp"
#include "haylen/debug/DrawingDestination.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/platform/Event.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"
#include "support/TestFiles.hpp"

namespace haylen::debug {

class DebugDrawingTest : public ::testing::Test {
  protected:
    [[nodiscard]] DebugPlugin& getPlugin() {
        return fixture.engine().getService<DebugPlugin>();
    }

    [[nodiscard]] std::vector<std::string> readDrawingNames() {
        std::vector<std::string> names;
        getPlugin().readDrawingNames(names);
        return names;
    }

    [[nodiscard]] bool isNamed(std::string_view drawing) {
        const std::vector<std::string> names = readDrawingNames();
        return std::ranges::find(names, drawing) != names.end();
    }

    void press(input::Key key) {
        platform::Event event;
        event.type = platform::Event::Type::KeyDown;
        event.key = key;
        fixture.engine().handleEvent(event);
        fixture.frames(1);
    }

    // Draws a texture in a world canvas and another in a screen canvas every frame, and returns the number of quads the last frame drew.
    std::size_t drawFrame(const graphics::Texture& texture) {
        // clang-format off
        fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([texture](core::Engine& engine) {
            graphics2d::Camera2D camera;
            engine.getService<graphics2d::Renderer2D>().beginWorld(camera);
            engine.getService<graphics2d::Renderer2D>().draw({.texture = texture, .position = {10.0F, 10.0F}});
            engine.getService<graphics2d::Renderer2D>().beginScreen();
            engine.getService<graphics2d::Renderer2D>().draw({.texture = texture, .position = {40.0F, 40.0F}});
        }));
        // clang-format on
        fixture.frames(1);
        return fixture.engine().getService<graphics2d::Renderer2D>().getStats().sprites;
    }

    [[nodiscard]] static std::map<std::string, std::string> files() {
        const std::vector<std::uint8_t> image = test::TestFiles::pngImage(8, 8, 0xFFFFFFFFU);
        return {{"content/units/hero.png", std::string(image.begin(), image.end())}};
    }

    test::EngineFixture fixture{files()};
};

TEST_F(DebugDrawingTest, RunsTheDrawersOfTheDrawingsThatAreOnInEveryCanvas) {
    DebugPlugin& plugin = getPlugin();
    std::vector<DrawingDestination> kinds;
    core::Connection drawer = plugin.addDrawer("marks", [&kinds](const DebugDrawClient& target) { kinds.push_back(target.getDestination()); });
    const graphics::Texture texture = fixture.engine().getGraphics().createTexture(graphics::Image(4, 4, math::Color::white()));

    static_cast<void>(drawFrame(texture));
    EXPECT_TRUE(kinds.empty());
    EXPECT_TRUE(isNamed("marks"));

    plugin.setDrawing("marks", true);
    static_cast<void>(drawFrame(texture));
    EXPECT_EQ(std::set(kinds.begin(), kinds.end()), (std::set{DrawingDestination::World, DrawingDestination::Screen}));
    EXPECT_EQ(plugin.getDrawings(), (std::vector<std::string>{"marks"}));

    // The key turns every drawing off while any is on, and then every drawing the engine and the app know.
    press(input::Key::F4);
    EXPECT_TRUE(plugin.getDrawings().empty());
    press(input::Key::F4);
    EXPECT_EQ(plugin.getDrawings(), readDrawingNames());
    plugin.setDrawKey(std::nullopt);
    press(input::Key::F4);
    EXPECT_EQ(plugin.getDrawings(), readDrawingNames());

    kinds.clear();
    drawer.disconnect();
    static_cast<void>(drawFrame(texture));
    EXPECT_TRUE(kinds.empty());
    EXPECT_FALSE(isNamed("marks"));
}

// A drawer whose owner ended draws no more and leaves after the next canvas, while a drawer without an owner stays until its connection ends.
TEST_F(DebugDrawingTest, ADrawerWhoseOwnerEndedLeavesAndOneWithoutAnOwnerStays) {
    DebugPlugin& plugin = getPlugin();
    core::LifetimeSource owner;
    int owned = 0;
    int unowned = 0;
    const core::Connection ownedDrawer = plugin.addDrawer("marks", [&owned](const DebugDrawClient&) { ++owned; }, owner.getLifetime());
    core::Connection unownedDrawer = plugin.addDrawer("marks", [&unowned](const DebugDrawClient&) { ++unowned; });
    const graphics::Texture texture = fixture.engine().getGraphics().createTexture(graphics::Image(4, 4, math::Color::white()));
    const core::Connection routes = plugin.addDrawer("routes", [](const DebugDrawClient&) {}, owner.getLifetime());
    plugin.setDrawing("marks", true);
    static_cast<void>(drawFrame(texture));
    EXPECT_GT(owned, 0);
    EXPECT_GT(unowned, 0);

    owner.end();
    EXPECT_FALSE(isNamed("routes"));
    const int ownedBefore = owned;
    const int unownedBefore = unowned;
    static_cast<void>(drawFrame(texture));
    EXPECT_EQ(owned, ownedBefore);
    EXPECT_GT(unowned, unownedBefore);
    EXPECT_FALSE(ownedDrawer.isConnected());
    EXPECT_TRUE(unownedDrawer.isConnected());

    unownedDrawer.disconnect();
    EXPECT_FALSE(isNamed("marks"));
}

// The bounds outline every textured quad and name each sprite after the path of the texture the assets loaded it from.
TEST_F(DebugDrawingTest, OutlinesSpritesWithTheNamesOfTheirTextures) {
    const graphics::Texture texture = fixture.engine().getAssets().load<graphics::Texture>("texture", "units/hero.png");
    const std::size_t plain = drawFrame(texture);
    EXPECT_EQ(plain, 2U);

    getPlugin().setDrawing("bounds2d", true);
    const std::size_t outlined = drawFrame(texture);
    EXPECT_GT(outlined, plain + 2U * 4U + 2U * std::string("units/hero.png").size() / 2U);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

TEST(DebugDrawingConfigTest, StartsWithTheDrawingsOfTheHaylenJson) {
    test::EngineFixture fixture({{"haylen.json", R"({"name": "Drawings", "identifier": "com.haylen.app.drawings", "debug": {"drawings": ["physics2d", "bounds2d"]}})"}});
    EXPECT_EQ(fixture.engine().getService<DebugPlugin>().getDrawings(), (std::vector<std::string>{"bounds2d", "physics2d"}));
    EXPECT_THROW(static_cast<void>(core::AppConfig::fromJson(core::Json::parse(R"({"debug": {"drawings": [""]}})"))), std::invalid_argument);
}

} // namespace haylen::debug
