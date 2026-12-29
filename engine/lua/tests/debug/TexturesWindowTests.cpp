#include <gtest/gtest.h>

#include <cstddef>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "debug/TexturesWindow.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/debug/DebugPlugin.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/ui/Gui.hpp"
#include "support/LuaUiFixture.hpp"

namespace haylen::lua::debug {

class TexturesWindowTest : public ::testing::Test, public test::LuaUiFixture {
  protected:
    TexturesWindowTest() : test::LuaUiFixture({{"haylen.json", R"({"name": "Textures", "identifier": "com.haylen.app.textures", "debug": {"console": true}})"}}) {}

    [[nodiscard]] haylen::core::Json read(std::string_view id, std::string_view property) {
        const std::shared_ptr<haylen::ui::Gui> gui = getEngine().getService<haylen::debug::DebugPlugin>().findWindow(haylen::debug::TexturesWindow::kTitle);
        const std::optional<haylen::core::Json> properties = gui ? gui->getProperties(id) : std::nullopt;
        if (!properties) {
            throw std::logic_error("The texture window shows no node \"" + std::string(id) + "\".");
        }

        return properties->at(std::string(property));
    }

    [[nodiscard]] std::size_t countTextures() {
        std::vector<haylen::graphics::Texture> living;
        getEngine().getGraphics().readTextures(living);
        return living.size();
    }
};

// Every kind of texture draws its picture with the level and the layer that the app picked, and nothing of the window stays on the GPU once it is hidden or the app let go of the texture.
TEST_F(TexturesWindowTest, ShowsTheLayerOfALevelOfEveryKindOfTexture) {
    struct Case {
        std::string_view texture;
        std::string_view display;
        std::string_view info;
        int mipLevel = 0;
        int layer = 0;
    };
    // clang-format off
    const std::vector<Case> cases{
        {.texture = "graphics.newTexture(16, 8)", .display = "nil", .info = "16 x 8, \"flat\", \"rgba8\", 5 mip levels, 684 B"},
        {.texture = "graphics.newTexture(16, 16, {kind = 'array', layers = 3, mipmaps = true})", .display = "{mipLevel = 1, layer = 2, channels = 'red'}", .info = "3 layers", .mipLevel = 1, .layer = 2},
        {.texture = "graphics.newTexture(8, 8, {kind = 'volume', depth = 4})", .display = "{layer = 3, low = 0.25, high = 0.5}", .info = "8 x 8 x 4", .layer = 3},
        {.texture = "graphics.newTexture(8, 8, {kind = 'cubeArray', layers = 12})", .display = "{layer = 9}", .info = "12 layers", .layer = 1},
        {.texture = "graphics.newRenderTarget(32, 32, {depthFormat = 'depth32Float', depthTexture = true}).depthTexture", .display = "{low = 0.9}", .info = "depth32Float"},
    };
    // clang-format on
    getFixture().runLua("graphics = require('haylen.graphics') debugging = require('haylen.debug') require('haylen.scene').push({}) debugging.setTexturesVisible(true)");
    frames(3);
    const std::size_t before = countTextures();

    for (const Case& entry : cases) {
        SCOPED_TRACE(entry.texture);
        getFixture().runLua("shown = " + std::string(entry.texture) + " debugging.showTexture(shown, " + std::string(entry.display) + ")");
        frames(3);
        EXPECT_EQ(getEngine().getError(), nullptr);
        EXPECT_EQ(read("view", "visible"), true);
        EXPECT_NE(read("info", "text").get<std::string>().find(entry.info), std::string::npos) << read("info", "text");
        EXPECT_EQ(read("mipLevel", "value"), entry.mipLevel);
        EXPECT_EQ(read("layer", "value"), entry.layer);
    }

    getFixture().runLua("shown = nil collectgarbage() collectgarbage()");
    frames(3);
    EXPECT_EQ(read("view", "visible"), false);
    EXPECT_EQ(countTextures(), before);

    getFixture().runLua("shown = graphics.newTexture(4, 4) debugging.showTexture(shown)");
    frames(3);
    getFixture().runLua("debugging.setTexturesVisible(false)");
    frames(3);
    EXPECT_EQ(countTextures(), before + 1);
    EXPECT_EQ(getEngine().getError(), nullptr);
}

} // namespace haylen::lua::debug
