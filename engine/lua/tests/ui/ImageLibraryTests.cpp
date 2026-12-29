#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "haylen/2d/graphics/DrawList2D.hpp"
#include "haylen/2d/graphics/Shape2D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/ImageLibrary.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/paint/DrawListPlayer.hpp"
#include "support/LuaUiFixture.hpp"

namespace haylen::lua::ui {

class ImageLibraryTest : public ::testing::Test, public test::LuaUiFixture {
  protected:
    static constexpr std::string_view kBadge = R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 12"><rect width="24" height="12" rx="6" fill="#FF3366"/><circle cx="6" cy="6" r="4" fill="currentColor"/></svg>)";
    static constexpr std::string_view kSquare = R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 100 100"><rect width="100" height="100" fill="#3366FF"/></svg>)";

    ImageLibraryTest() : LuaUiFixture({{"content/icons/badge.svg", std::string(kBadge)}, {"content/icons/square.svg", std::string(kSquare)}, {"content/icons/broken.svg", "not a picture"}, {"plugins/ocean-kit/plugin.json", "{}"}, {"plugins/ocean-kit/content/icons/buoy.svg", std::string(kBadge)}}) {}

    [[nodiscard]] haylen::ui::Context& getContext() {
        return getUi().getContext();
    }

    // Tells whether a shape, a text or a picture the GUIs drew in the last frame has the color.
    [[nodiscard]] bool drawsColor(haylen::math::Color color) {
        const std::uint32_t packed = color.toRgba8();
        const haylen::ui::DrawListPlayer::Drawn drawn = inspect(getUi());
        const bool shape = std::ranges::any_of(drawn.shapes, [packed](const haylen::graphics2d::Shape2D& candidate) { return candidate.color.toRgba8() == packed; });
        const bool text = std::ranges::any_of(drawn.texts, [packed](const haylen::ui::DrawListPlayer::DrawnText& candidate) { return candidate.style.color.toRgba8() == packed; });
        const bool image = std::ranges::any_of(drawn.images, [packed](const haylen::graphics2d::DrawList2D::Image& candidate) { return candidate.tint.toRgba8() == packed; });
        return shape || text || image;
    }

    // Returns the tint of the first picture the GUIs drew from the texture in the last frame, or nothing when none drew.
    [[nodiscard]] std::optional<std::uint32_t> findTextureColor(const haylen::graphics::Texture& texture) {
        const haylen::ui::DrawListPlayer::Drawn drawn = inspect(getUi());
        const auto image = std::ranges::find_if(drawn.images, [&texture](const haylen::graphics2d::DrawList2D::Image& candidate) { return candidate.texture == texture; });
        if (image == drawn.images.end()) {
            return std::nullopt;
        }

        return image->tint.toRgba8();
    }
};

TEST_F(ImageLibraryTest, ShowsSvgDocumentsAtTheSizeTheyGiveThemselves) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "image", "id": "badge", "image": "icons/badge.svg", "scale": 2}, {"kind": "imageButton", "id": "button", "image": "icons/badge.svg"}]})");
    ASSERT_TRUE(getFixture().frameUntil([&] { return getBounds(*gui, "badge").width > 0.0F; }));
    EXPECT_EQ(getBounds(*gui, "badge").getSize(), haylen::math::Vec2(48.0F, 24.0F));
    EXPECT_EQ(getBounds(*gui, "button").getSize(), haylen::math::Vec2(24.0F, 12.0F));
    EXPECT_EQ(getContext().getImageSize("icons/badge.svg"), haylen::math::Vec2(24.0F, 12.0F));

    // The constructor of Lua makes the same button, scaled by its property.
    getFixture().runLua("ui = require('haylen.ui') made = ui.mount(ui.column{ui.imageButton{id = 'plain', image = 'icons/badge.svg'}, ui.imageButton{id = 'scaled', image = 'icons/badge.svg', scale = 2}}, {placement = 'screen'})");
    ASSERT_TRUE(getFixture().frameUntil([&] { return getFixture().lua("local area = made:bounds('scaled') return tostring(area ~= nil and area.width > 0)") == "true"; }));
    EXPECT_EQ(getFixture().lua("local plain, scaled = made:bounds('plain'), made:bounds('scaled') return tostring(scaled.width == plain.width * 2 and scaled.height == plain.height * 2 and plain.width == plain.height * 2)"), "true");
    EXPECT_EQ(getEngine().getError(), nullptr);
}

// A GUI of a surface lays out again as its picture arrives, as a GUI of the screen does.
TEST_F(ImageLibraryTest, ShowsAPictureThatArrivesOnASurface) {
    getFixture().runLua("ui = require('haylen.ui') surface = ui.newSurface({width = 200, height = 100}) shown = ui.mount(ui.column{ui.image{id = 'badge', image = 'icons/badge.svg'}}, {surface = surface})");
    ASSERT_TRUE(getFixture().frameUntil([&] { return getFixture().lua("local area = shown:bounds('badge') return tostring(area ~= nil and area.width > 0)") == "true"; }));
    EXPECT_EQ(getFixture().lua("local area = shown:bounds('badge') return area.width .. ' ' .. area.height"), "24.0 12.0");
}

TEST_F(ImageLibraryTest, TintsTheIconOfAButtonLikeItsTextOrInItsIconColor) {
    getFixture().runLua("ui = require('haylen.ui') gui = ui.mount(ui.button{id = 'tool', text = 'Tool', icon = 'icons/badge.svg', variant = 'toolbar'}, {placement = 'screen'})");
    const float iconSize = getUi().getTheme().getMetric(haylen::ui::Theme::Metric::IconSize);
    ASSERT_TRUE(getFixture().frameUntil([&] { return getContext().getImage("icons/badge.svg", {iconSize, iconSize}).isValid(); }));
    frames(2);
    const haylen::graphics::Texture icon = getContext().getImage("icons/badge.svg", {iconSize, iconSize});
    EXPECT_EQ(findTextureColor(icon), getUi().getTheme().getColor(haylen::ui::Theme::Color::Text).toRgba8());

    getFixture().runLua("gui:set('tool', {iconColor = 'danger'})");
    frames(2);
    EXPECT_EQ(findTextureColor(icon), getUi().getTheme().getColor(haylen::ui::Theme::Color::Danger).toRgba8());

    getFixture().runLua("gui:set('tool', {iconColor = false})");
    frames(2);
    EXPECT_EQ(findTextureColor(icon), haylen::math::Color::white().toRgba8());
    EXPECT_NE(getFixture().lua("gui:set('tool', {iconColor = true})").find(R"(The property "iconColor" of a "button" must name a theme color such as "accent" or "textMuted", or be "false".)"), std::string::npos);
}

// A picture drawn with `currentColor` in an item follows the text of the item through every theme, so it never vanishes on a light one.
TEST_F(ImageLibraryTest, TintsThePicturesOfItemsLikeTheirText) {
    // clang-format off
    getFixture().runLua(R"(
        ui = require('haylen.ui')
        gui = ui.mount(ui.column{
            ui.list{id = 'list', items = {{id = 'one', text = 'One', image = 'icons/badge.svg'}}},
            ui.tree{id = 'tree', items = {{id = 'two', text = 'Two', image = 'icons/square.svg'}}},
        }, {placement = 'screen'})
    )");
    // clang-format on
    const float iconSize = getUi().getTheme().getMetric(haylen::ui::Theme::Metric::IconSize);
    const auto badge = [&] { return getContext().getImage("icons/badge.svg", {iconSize, iconSize}); };
    const auto square = [&] { return getContext().getImage("icons/square.svg", {iconSize, iconSize}); };
    ASSERT_TRUE(getFixture().frameUntil([&] { return badge().isValid() && square().isValid(); }));
    frames(2);
    const auto text = [&] { return getUi().getTheme().getColor(haylen::ui::Theme::Color::Text).toRgba8(); };
    EXPECT_EQ(findTextureColor(badge()), text());
    EXPECT_EQ(findTextureColor(square()), text());

    getFixture().runLua("ui.setTheme('light')");
    frames(2);
    EXPECT_EQ(findTextureColor(badge()), text());

    // An item names a theme color for its picture, or keeps the colors of the picture with false.
    getFixture().runLua("gui:set('list', {items = {{id = 'one', text = 'One', image = 'icons/badge.svg', iconColor = 'danger'}}})");
    getFixture().runLua("gui:set('tree', {items = {{id = 'two', text = 'Two', image = 'icons/square.svg', iconColor = false}}})");
    frames(2);
    EXPECT_EQ(findTextureColor(badge()), getUi().getTheme().getColor(haylen::ui::Theme::Color::Danger).toRgba8());
    EXPECT_EQ(findTextureColor(square()), haylen::math::Color::white().toRgba8());

    EXPECT_NE(getFixture().lua("gui:set('list', {items = {{id = 'one', iconColor = 'crimson'}}})").find(R"(The property "items.iconColor" of a "list" must name a theme color such as "accent" or "textMuted", or be "false".)"), std::string::npos);
    EXPECT_EQ(getEngine().getError(), nullptr);
}

TEST_F(ImageLibraryTest, PaintsThemeSurfacesWithSvgDocuments) {
    getUi().addTheme(getEngine(), haylen::core::JsonReader(haylen::core::Json::parse(R"({"name": "vector", "surfaces": {"panel": {"image": "icons/square.svg", "slice": 20, "scale": 2, "padding": 8}}})"), "theme.json"));
    getUi().setTheme("vector");
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "panel", "id": "box", "width": 400, "height": 300, "children": [{"kind": "label", "id": "inside", "text": "Inside"}]}]})");

    // The raster covers the pixels of the borders at their scale, and the frame draws with it.
    const float pixels = 2.0F * getUi().getBackend().getDensity().x;
    ASSERT_TRUE(getFixture().frameUntil([&] { return getContext().getImageAtScale("icons/square.svg", pixels).isValid(); }));
    frames(2);
    const haylen::graphics::Texture raster = getContext().getImageAtScale("icons/square.svg", pixels);
    const haylen::ui::DrawListPlayer::Drawn drawn = inspect(getUi());
    EXPECT_TRUE(std::ranges::any_of(drawn.nineSlices, [&raster](const haylen::graphics2d::DrawList2D::NineSlice& slice) { return slice.slice.texture == raster; }));
    EXPECT_GE(getBounds(*gui, "inside").x - getBounds(*gui, "box").x, 8.0F);
    EXPECT_EQ(getFixture().lua("local panel = require('haylen.ui').themeSurface('panel') return panel.vector .. ' ' .. tostring(panel.slice ~= nil) .. ' ' .. string.format('%.2f', panel.scale * panel.slice.texture.width / 100)"), "icons/square.svg true 2.00");
    EXPECT_EQ(getEngine().getError(), nullptr);

    // Borders that do not fit inside the document stop the app once it loaded.
    getUi().addTheme(getEngine(), haylen::core::JsonReader(haylen::core::Json::parse(R"({"name": "wide", "surfaces": {"panel": {"image": "icons/square.svg", "slice": 60}}})"), "theme.json"));
    getUi().setTheme("wide");
    ASSERT_TRUE(getFixture().frameUntil([&] { return getEngine().getError() != nullptr; }));
    EXPECT_NE(std::string_view(getEngine().getError()->what()).find("The borders of a nine-slice must fit inside its source rectangle"), std::string::npos);
}

TEST_F(ImageLibraryTest, ReadsSvgPicturesAndCornersFromLua) {
    // clang-format off
    EXPECT_EQ(getFixture().lua(R"(
        local ui = require('haylen.ui')
        ui.mount(ui.image{image = 'icons/badge.svg', radius = 12, fit = 'cover', width = 120, height = 60})
        return 'mounted'
    )"), "mounted");
    EXPECT_EQ(getFixture().lua(R"(
        local ui = require('haylen.ui')
        local ok, message = pcall(ui.mount, ui.image{image = 'icons/badge.svg', radius = 5000})
        return message
    )"), "The property \"radius\" of an \"image\" must be from 0 to 4096.");
    // clang-format on
}

// Images made at run time take names that every image value of the UI takes: a render target that renders every frame, a texture, an image and a vector image. The image added last under a name answers it, until its owner or its connection ends.
TEST_F(ImageLibraryTest, ShowsTexturesRenderTargetsAndImagesMadeAtRunTime) {
    // clang-format off
    getFixture().runLua(R"(
        ui = require('haylen.ui')
        graphics = require('haylen.graphics')
        graphics2d = require('haylen.graphics2d')
        minimap = graphics.newRenderTarget(64, 32)
        camera = graphics2d.newCamera()
        ui.addImage('@minimap', minimap)
        swatch = ui.addImage('@swatch', graphics.newTexture(8, 8, {fill = '#FF00FF00'}))
        scene = {}
        stamp = ui.addImage('@stamp', graphics.newImage(10, 6, '#FFFF0000'))
        ui.addImage('@stamp', graphics.newImage(4, 4), {owner = scene})
        ui.addImage('@stamp', graphics.newImage(8, 8), {owner = scene}):disconnect()
        ui.addImage('@badge', graphics.newVectorImage('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 12"><rect width="24" height="12" fill="#3366FF"/></svg>'))
        require('haylen.scene').push({render = function()
            graphics2d.beginTarget(minimap, camera, {clear = '#FF203040'})
            graphics2d.drawCircle(0, 0, 10, '#FFFFFFFF')
        end})
    )");
    // clang-format on
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "image", "id": "map", "image": "@minimap"}, {"kind": "icon", "id": "swatch", "image": "@swatch"}, {"kind": "image", "id": "stamp", "image": "@stamp"}, {"kind": "image", "id": "badge", "image": "@badge", "scale": 2}]})");
    ASSERT_TRUE(getFixture().frameUntil([&] { return getBounds(*gui, "badge").width > 0.0F; }));
    EXPECT_EQ(getFixture().engine().getError(), nullptr);
    EXPECT_EQ(getBounds(*gui, "map").getSize(), haylen::math::Vec2(64.0F, 32.0F));
    EXPECT_EQ(getBounds(*gui, "stamp").getSize(), haylen::math::Vec2(10.0F, 6.0F));
    EXPECT_EQ(getBounds(*gui, "badge").getSize(), haylen::math::Vec2(48.0F, 24.0F));
    EXPECT_TRUE(drawsColor(haylen::math::Color::white()));

    haylen::ui::ImageLibrary& library = getUi().getImages();
    EXPECT_EQ(library.getTexture("@swatch", haylen::graphics::Texture::Filter::Linear, 1.0F).getSize(), haylen::math::Vec2(8.0F, 8.0F));
    getFixture().runLua("swatch:disconnect()");
    EXPECT_THROW(static_cast<void>(library.getTexture("@swatch", haylen::graphics::Texture::Filter::Linear, 1.0F)), std::runtime_error);
    EXPECT_NE(getFixture().lua("ui.addImage('minimap', minimap)").find("A UI image made at run time has a name that starts with \"@\" and holds no \"/\", such as \"@minimap\", not \"minimap\"."), std::string::npos);
    EXPECT_NE(getFixture().lua("ui.addImage('@x', 5)").find("haylen.Texture expected"), std::string::npos);
    getFixture().runLua("stamp:disconnect()");
    getFixture().frames(2);
    ASSERT_NE(getFixture().engine().getError(), nullptr);
    EXPECT_NE(std::string(getFixture().engine().getError()->what()).find("The UI image \"@stamp\" could not be loaded. No image of that name was added with \"ui.addImage\"."), std::string::npos);
}

} // namespace haylen::lua::ui
