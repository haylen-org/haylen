#include <gtest/gtest.h>

#include <string>
#include <string_view>
#include <vector>

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/Window.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/Style.hpp"
#include "haylen/ui/Theme.hpp"
#include "support/TestFiles.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

class StyleTest : public ::testing::Test, public test::UiFixture {
  protected:
    StyleTest() : UiFixture({{"content/ui/frame.png", test::TestFiles::toText(test::TestFiles::pngImage(24, 24, 0xFFFFFFFFU))}, {"content/ui/dot.png", test::TestFiles::toText(test::TestFiles::pngImage(8, 8, 0xFFFFFFFFU))}}) {}

    [[nodiscard]] math::Color getThemeColor(Theme::Color role) {
        return getUi().getTheme().getColor(role);
    }

    // Runs a frame and tells whether the renderer drew a quad of the texture.
    [[nodiscard]] bool drawsTexture(std::string_view path) {
        bool found = false;
        graphics2d::Renderer2D& renderer = getEngine().getService<graphics2d::Renderer2D>();
        // clang-format off
        core::Connection overlay = renderer.addCanvasOverlay([&found, path](graphics2d::Renderer2D& drawing) {
            drawing.visitDrawn([&found, path](const graphics2d::Renderer2D::Drawn& drawn) {
                found = found || drawn.label == path;
            });
        });
        // clang-format on
        frames();
        overlay.disconnect();
        return found;
    }
};

TEST_F(StyleTest, OverridesTheThemeForANodeAndTheNodesInsideIt) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [
        {"kind": "button", "id": "plain", "text": "Plain"},
        {"kind": "row", "id": "styled", "style": {"metrics": {"controlHeight": 100}, "fonts": {"button": {"size": 50}}, "colors": {"accent": "#FF00FF00"}}, "children": [
            {"kind": "button", "id": "inside", "text": "Plain"},
            {"kind": "column", "style": {"metrics": {"controlHeight": 40}}, "children": [{"kind": "button", "id": "deeper", "text": "Plain"}]}
        ]}
    ]})");
    // clang-format on
    EXPECT_EQ(getBounds(*gui, "plain").height, getUi().getTheme().getMetric(Theme::Metric::ControlHeight));
    EXPECT_EQ(getBounds(*gui, "inside").height, 100.0F);
    EXPECT_GT(getBounds(*gui, "inside").width, getBounds(*gui, "plain").width);
    EXPECT_EQ(getBounds(*gui, "deeper").height, 40.0F);

    // A style set again replaces the one before, and a null style goes back to the theme.
    gui->set("styled", {{"style", {{"metrics", {{"controlHeight", 80}}}}}});
    frames();
    EXPECT_EQ(getBounds(*gui, "inside").height, 80.0F);
    gui->set("styled", {{"style", nullptr}});
    frames();
    EXPECT_EQ(getBounds(*gui, "inside").height, getBounds(*gui, "plain").height);
}

// A role a style names for a color comes from the theme of its node or from the layers outside the style, never from the same style.
TEST_F(StyleTest, ResolvesTheThemeColorsAStyleNames) {
    Context& context = getUi().getContext();
    const Style outer = Style::fromJson(core::Json::parse(R"({"colors": {"accent": "#FF00FF00"}})"), "row.style");
    const Style inner = Style::fromJson(core::Json::parse(R"({"colors": {"panel": "accent", "success": "#FFFF0000", "border": "success"}})"), "row.style");
    context.pushStyle("", &inner, false);
    EXPECT_EQ(context.getColor(Theme::Color::Panel), getThemeColor(Theme::Color::Accent));
    EXPECT_EQ(context.getColor(Theme::Color::Border), getThemeColor(Theme::Color::Success));
    EXPECT_EQ(context.getColor(Theme::Color::Success), math::Color::fromHex(0xFFFF0000U));
    context.popStyle();

    context.pushStyle("", &outer, false);
    context.pushStyle("", &inner, false);
    EXPECT_EQ(context.getColor(Theme::Color::Panel), math::Color::fromHex(0xFF00FF00U));
    context.popStyle();
    const Theme* light = getUi().findTheme("light");
    ASSERT_NE(light, nullptr);
    context.pushStyle("light", &inner, false);
    EXPECT_EQ(context.getColor(Theme::Color::Panel), light->getColor(Theme::Color::Accent));
    context.popStyle();
    context.popStyle();
}

TEST_F(StyleTest, DrawsASubtreeWithAnotherRegisteredTheme) {
    getUi().addTheme(getEngine(), core::JsonReader(core::Json::parse(R"({"name": "roomy", "metrics": {"controlHeight": 90}})"), "theme.json"), "light");
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "button", "id": "dark", "text": "Dark"}, {"kind": "panel", "theme": "roomy", "children": [{"kind": "button", "id": "roomy", "text": "Roomy"}]}]})");
    EXPECT_EQ(getBounds(*gui, "roomy").height, 90.0F);
    EXPECT_EQ(getBounds(*gui, "dark").height, getUi().getTheme().getMetric(Theme::Metric::ControlHeight));

    // A theme that is not registered stops the app when the node draws.
    gui->set("dark", {{"theme", "missing"}});
    frames();
    ASSERT_NE(getEngine().getError(), nullptr);
    EXPECT_NE(std::string_view(getEngine().getError()->what()).find("The UI has no theme named \"missing\"."), std::string::npos);
}

TEST_F(StyleTest, PaintsTheSurfacesAStyleGivesOnceTheirImagesLoad) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "button", "id": "framed", "text": "Framed", "style": {"surfaces": {"button": {"image": "ui/frame.png", "slice": 8}}}}, {"kind": "button", "text": "Flat"}]})");
    EXPECT_TRUE(getFixture().frameUntil([&] { return drawsTexture("ui/frame.png"); }));

    // A style that sets a surface to flat colors paints it so, whatever the theme has.
    gui->set("framed", {{"style", {{"surfaces", {{"button", false}}}}}});
    EXPECT_FALSE(drawsTexture("ui/frame.png"));
}

TEST_F(StyleTest, ReportsTheProblemsOfAStyle) {
    // clang-format off
    const std::vector<std::pair<std::string, std::string>> cases{
        {R"({"kind": "button", "style": "big"})", R"(The property "style" of a "button" must be a table of style values, parts and blocks of states and conditions.)"},
        {R"({"kind": "button", "style": {"sizes": {}}})", R"(The property "style.sizes" of a "button" names no part of a "button", whose parts are "focusRing", "icon" and "label".)"},
        {R"({"kind": "button", "style": {"colors": {"purple": "#FFFFFFFF"}}})", R"(The key "colors" of the property "style" of a "button" has the unknown key "purple".)"},
        {R"({"kind": "button", "style": {"colors": {"accent": "blue"}}})", R"(The key "colors.accent" of the property "style" of a "button" needs a color such as "#FF2E7D32" or a theme color such as "accent" or "textMuted", not "blue".)"},
        {R"({"kind": "button", "style": {"colors": {"accent": "#blue"}}})", R"(The key "colors.accent" of the property "style" of a "button" needs a color such as "#RRGGBB" or "#AARRGGBB", not "#blue".)"},
        {R"({"kind": "button", "style": {"metrics": {"controlHeight": -1}}})", R"(The key "metrics.controlHeight" of the property "style" of a "button" needs a number of 0 or more, not -1.)"},
        {R"({"kind": "button", "style": {"fonts": {"button": {"size": 0}}}})", R"(The key "fonts.button.size" of the property "style" of a "button" needs a number above 0, not 0.)"},
        {R"({"kind": "button", "style": {"fonts": {"huge": {}}}})", R"(The key "fonts" of the property "style" of a "button" has the unknown key "huge".)"},
        {R"({"kind": "button", "style": {"surfaces": {"floor": false}}})", R"(The key "surfaces" of the property "style" of a "button" has the unknown key "floor".)"},
        {R"({"kind": "button", "style": {"surfaces": {"button": {"slice": 8}}}})", R"(The surface "button" of the property "style" of a "button" lacks the key "image".)"},
        {R"({"kind": "button", "style": {"sounds": {"click": false}}})", R"(The key "sounds" of the property "style" of a "button" has the unknown key "click".)"},
        {R"({"kind": "button", "style": {"sounds": {"press": "ui/tap.wav"}}})", R"(The key "sounds.press" of the property "style" of a "button" needs an object, not "ui/tap.wav".)"},
        {R"({"kind": "button", "style": {"sounds": {"press": {"volume": 1}}}})", R"(The property "style" of a "button" lacks the key "sounds.press.sound".)"},
        {R"({"kind": "button", "style": {"sounds": {"press": {"sound": "ui/tap.wav", "loud": true}}}})", R"(The key "sounds.press" of the property "style" of a "button" has the unknown key "loud". It takes "sound", "bus", "volume" or "interval".)"},
        {R"({"kind": "button", "cursor": "hand"})", R"(The property "cursor" of a "button" must be "default", "arrow", "iBeam", "crosshair", "pointingHand", "resizeHorizontal", "resizeVertical", "resizeDiagonalDown", "resizeDiagonalUp", "resizeAll" or "notAllowed".)"},
    };
    // clang-format on
    for (const auto& [node, message] : cases) {
        try {
            static_cast<void>(getUi().createGui(core::Json::parse(node)));
            ADD_FAILURE() << node;
        } catch (const std::invalid_argument& error) {
            EXPECT_EQ(std::string(error.what()), message);
        }
    }
}

TEST_F(StyleTest, ShowsTheCursorOfTheNodeUnderThePointer) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "label", "id": "link", "text": "Open the map", "cursor": "pointingHand"}, {"kind": "label", "id": "plain", "text": "Plain"}]})");
    pointer(platform::Event::Type::MouseMove, getBounds(*gui, "link").getCenter());
    frames(2);
    EXPECT_EQ(getFixture().device().getCursor(), platform::Window::Cursor::PointingHand);
    pointer(platform::Event::Type::MouseMove, getBounds(*gui, "plain").getCenter());
    frames(2);
    EXPECT_EQ(getFixture().device().getCursor(), platform::Window::Cursor::Default);
}

} // namespace haylen::ui
