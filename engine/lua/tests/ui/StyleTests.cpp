#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/2d/graphics/DrawList2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/Shape2D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/Window.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Style.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/paint/DrawList.hpp"
#include "haylen/ui/paint/DrawListPlayer.hpp"
#include "support/LuaUiFixture.hpp"
#include "support/TestFiles.hpp"

namespace haylen::lua::ui {

class StyleTest : public ::testing::Test, public test::LuaUiFixture {
  protected:
    StyleTest() : LuaUiFixture({{"content/ui/frame.png", test::TestFiles::toText(test::TestFiles::pngImage(24, 24, 0xFFFFFFFFU))}, {"content/ui/dot.png", test::TestFiles::toText(test::TestFiles::pngImage(8, 8, 0xFFFFFFFFU))}}) {}

    [[nodiscard]] haylen::math::Color getThemeColor(haylen::ui::Theme::Color role) {
        return getUi().getTheme().getColor(role);
    }

    // The opacity the last frame drew a text with, or -1 when it drew no such text.
    [[nodiscard]] float getTextAlpha(std::string_view content) {
        const haylen::ui::DrawListPlayer::Drawn drawn = inspect(getUi());
        const auto text = std::ranges::find(drawn.texts, content, &haylen::ui::DrawListPlayer::DrawnText::content);
        return text != drawn.texts.end() ? text->style.color.a : -1.0F;
    }

    // Tells whether a shape, a text or an image the GUIs drew in the last frame has the color.
    [[nodiscard]] bool drawsColor(haylen::math::Color color) {
        const std::uint32_t packed = color.toRgba8();
        const haylen::ui::DrawListPlayer::Drawn drawn = inspect(getUi());
        const bool shape = std::ranges::any_of(drawn.shapes, [packed](const haylen::graphics2d::Shape2D& candidate) { return candidate.color.toRgba8() == packed; });
        const bool text = std::ranges::any_of(drawn.texts, [packed](const haylen::ui::DrawListPlayer::DrawnText& candidate) { return candidate.style.color.toRgba8() == packed; });
        const bool image = std::ranges::any_of(drawn.images, [packed](const haylen::graphics2d::DrawList2D::Image& candidate) { return candidate.tint.toRgba8() == packed; });
        return shape || text || image;
    }

    // Runs a frame and tells whether the renderer drew a quad of the texture.
    [[nodiscard]] bool drawsTexture(std::string_view path) {
        bool found = false;
        haylen::graphics2d::Renderer2D& renderer = getEngine().getService<haylen::graphics2d::Renderer2D>();
        // clang-format off
        haylen::core::Connection overlay = renderer.addCanvasOverlay([&found, path](haylen::graphics2d::Renderer2D& drawing) {
            drawing.visitDrawn([&found, path](const haylen::graphics2d::Renderer2D::Drawn& drawn) {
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
    EXPECT_EQ(getBounds(*gui, "plain").height, getUi().getTheme().getMetric(haylen::ui::Theme::Metric::ControlHeight));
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
    haylen::ui::Context& context = getUi().getContext();
    const haylen::ui::Style outer = haylen::ui::Style::fromJson(haylen::core::Json::parse(R"({"colors": {"accent": "#FF00FF00"}})"), "row.style");
    const haylen::ui::Style inner = haylen::ui::Style::fromJson(haylen::core::Json::parse(R"({"colors": {"panel": "accent", "success": "#FFFF0000", "border": "success"}})"), "row.style");
    context.pushStyle("", &inner, false);
    EXPECT_EQ(context.getColor(haylen::ui::Theme::Color::Panel), getThemeColor(haylen::ui::Theme::Color::Accent));
    EXPECT_EQ(context.getColor(haylen::ui::Theme::Color::Border), getThemeColor(haylen::ui::Theme::Color::Success));
    EXPECT_EQ(context.getColor(haylen::ui::Theme::Color::Success), haylen::math::Color::fromHex(0xFF0000FFU));
    context.popStyle();

    context.pushStyle("", &outer, false);
    context.pushStyle("", &inner, false);
    EXPECT_EQ(context.getColor(haylen::ui::Theme::Color::Panel), haylen::math::Color::fromHex(0x00FF00FFU));
    context.popStyle();
    const haylen::ui::Theme* light = getUi().findTheme("light");
    ASSERT_NE(light, nullptr);
    context.pushStyle("light", &inner, false);
    EXPECT_EQ(context.getColor(haylen::ui::Theme::Color::Panel), light->getColor(haylen::ui::Theme::Color::Accent));
    context.popStyle();
    context.popStyle();
}

// The role resolves each frame against the active theme, so a styled node follows a theme switch without being built again.
TEST_F(StyleTest, FollowsTheActiveThemeInTheColorsAStyleNames) {
    getFixture().runLua("ui = require('haylen.ui') gui = ui.mount(ui.row{id = 'styled', style = {colors = {text = 'accent'}}, ui.icon{image = 'ui/dot.png', color = 'text'}}, {placement = 'screen'})");
    frames(1);
    ASSERT_TRUE(getFixture().frameUntil([&] { return drawsColor(getThemeColor(haylen::ui::Theme::Color::Accent)); }));
    const haylen::math::Color dark = getThemeColor(haylen::ui::Theme::Color::Accent);
    getFixture().runLua("ui.setTheme('light')");
    frames(2);
    EXPECT_NE(getThemeColor(haylen::ui::Theme::Color::Accent), dark);
    EXPECT_TRUE(drawsColor(getThemeColor(haylen::ui::Theme::Color::Accent)));
    EXPECT_FALSE(drawsColor(dark));
    EXPECT_NE(getFixture().lua("gui:set('styled', {style = {colors = {text = 'ink'}}})").find(R"(needs a color such as "#FF2E7D32" or a theme color such as "accent" or "textMuted", not "ink".)"), std::string::npos);
}

TEST_F(StyleTest, DrawsASubtreeWithAnotherRegisteredTheme) {
    getUi().addTheme(getEngine(), haylen::core::JsonReader(haylen::core::Json::parse(R"({"name": "roomy", "metrics": {"controlHeight": 90}})"), "theme.json"), "light");
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "button", "id": "dark", "text": "Dark"}, {"kind": "panel", "theme": "roomy", "children": [{"kind": "button", "id": "roomy", "text": "Roomy"}]}]})");
    EXPECT_EQ(getBounds(*gui, "roomy").height, 90.0F);
    EXPECT_EQ(getBounds(*gui, "dark").height, getUi().getTheme().getMetric(haylen::ui::Theme::Metric::ControlHeight));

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
            static_cast<void>(getUi().createGui(haylen::core::Json::parse(node)));
            ADD_FAILURE() << node;
        } catch (const std::invalid_argument& error) {
            EXPECT_EQ(std::string(error.what()), message);
        }
    }
}

TEST_F(StyleTest, SetsTheStyleOfANodeFromLua) {
    const haylen::math::Color green = haylen::math::Color::fromRgba8(0, 200, 0);
    getFixture().runLua("ui = require('haylen.ui') gui = ui.mount(ui.column{padding = 100, ui.button{id = 'coded', text = 'Coded'}}, {placement = 'screen'})");
    frames(2);
    EXPECT_FALSE(drawsColor(green));

    getFixture().runLua("gui:setStyle('coded', {background = '#FF00C800', radius = 12, hovered = {background = 'accent'}})");
    frames(2);
    EXPECT_TRUE(drawsColor(green));
    EXPECT_EQ(getFixture().lua("return gui:get('coded').style.radius"), "12");

    // A nil style gives the node back the look of its theme.
    getFixture().runLua("gui:setStyle('coded', nil)");
    frames(2);
    EXPECT_FALSE(drawsColor(green));

    EXPECT_EQ(getFixture().lua("gui:setStyle('coded', {track = {background = 'accent'}})"), R"(error: test:1: The property "style.track" of a "button" names no part of a "button", whose parts are "focusRing", "icon" and "label".)");
    EXPECT_EQ(getFixture().lua("gui:setStyle('missing', {background = 'accent'})"), R"(error: test:1: The GUI has no node with the id "missing".)");
}

// Every node takes a variant and classes of the theme besides its own style, and an unknown variant draws the default look.
TEST_F(StyleTest, StylesNodesByTheirVariantsAndClasses) {
    getUi().addTheme(getEngine(), haylen::core::JsonReader(haylen::core::Json::parse(R"({"name": "classes", "classes": {"quiet": {"background": "#FF0000C8"}}})"), "theme.json"));
    getUi().setTheme("classes");
    getFixture().runLua("ui = require('haylen.ui') gui = ui.mount(ui.column{padding = 100, ui.button{id = 'go', text = 'Go', variant = 'primary'}, ui.card{id = 'note', class = 'quiet', ui.label{text = 'Note'}}}, {placement = 'screen'})");
    frames(2);
    EXPECT_TRUE(drawsColor(getThemeColor(haylen::ui::Theme::Color::Accent)));
    EXPECT_TRUE(drawsColor(haylen::math::Color::fromRgba8(0, 0, 200)));
    EXPECT_EQ(getFixture().lua("return gui:get('note').class"), "quiet");

    getFixture().runLua("gui:set('go', {variant = 'unknown'})");
    frames(2);
    EXPECT_FALSE(drawsColor(getThemeColor(haylen::ui::Theme::Color::Accent)));
    EXPECT_EQ(getFixture().lua("return gui:get('go').variant"), "unknown");
}

// A switch of theme moves through a transition that names a duration and an easing of the theme, and a style reads the tokens of the theme by name.
TEST_F(StyleTest, SwitchesThemesThroughATransitionFromLua) {
    getUi().addTheme(getEngine(), haylen::core::JsonReader(haylen::core::Json::parse(R"({"name": "harbor", "palette": {"brand": "#FF00C800"}})"), "theme.json"));
    getUi().addTheme(getEngine(), haylen::core::JsonReader(haylen::core::Json::parse(R"({"name": "ocean", "palette": {"brand": "#FF0000C8"}, "tokens": {"space": {"medium": 24}}})"), "theme.json"));
    getUi().setTheme("harbor");
    getFixture().runLua("ui = require('haylen.ui') gui = ui.mount(ui.row{id = 'box', width = 100, height = 100, style = {background = 'palette.brand', padding = 'space.medium', elevation = 'elevation.2'}}, {placement = 'screen'})");
    frames(2);
    EXPECT_EQ(getFixture().lua("return ui.themeToken('palette.brand'):toHex()"), "#FF00C800");

    getFixture().runLua("ui.setTheme('ocean', {transition = {duration = 'motion.medium', easing = 'motion.emphasized'}})");
    frames(2);
    EXPECT_TRUE(getUi().isThemeMoving());
    frames(60);
    EXPECT_FALSE(getUi().isThemeMoving());
    EXPECT_EQ(getEngine().getError(), nullptr);
    EXPECT_EQ(getFixture().lua("return ui.themeToken('palette.brand'):toHex()"), "#FF0000C8");

    EXPECT_EQ(getFixture().lua("return ui.themeToken('space.medium')"), "24.0");
    EXPECT_EQ(getFixture().lua("return ui.themeToken('type.titleLarge').weight"), "600");
    EXPECT_EQ(getFixture().lua("return #ui.themeToken('motion.standard')"), "4");
    EXPECT_EQ(getFixture().lua("ui.setTheme('dark', {transition = 'motion.slow'})"), R"(error: test:1: The duration of a theme transition must be a number of seconds or a duration of the theme: "motion.short", "motion.medium" or "motion.long".)");
    EXPECT_EQ(getFixture().lua("ui.setTheme('dark', {fade = 1})"), R"(error: test:1: Unknown option "fade".)");
    EXPECT_NE(getFixture().lua("return ui.themeToken('space.huge')").find("The theme has no token named \"space.huge\"."), std::string::npos);

    // Forced colors that the app gives draw every color role in them, and the theme comes back once the UI follows the system again.
    getFixture().runLua("ui.setForcedColors({canvas = '#000000', canvasText = '#FFFFFF', linkText = '#00FFFF', grayText = '#808080', highlight = '#00FF00', highlightText = '#000000', buttonFace = '#000000', buttonText = '#FFFFFF'})");
    frames(2);
    EXPECT_EQ(getThemeColor(haylen::ui::Theme::Color::Background).toRgba8(), haylen::math::Color::black().toRgba8());
    EXPECT_EQ(getThemeColor(haylen::ui::Theme::Color::Accent).toRgba8(), haylen::math::Color::fromRgba8(0, 255, 0).toRgba8());
    getFixture().runLua("ui.setForcedColors('system')");
    frames(2);
    EXPECT_NE(getThemeColor(haylen::ui::Theme::Color::Background).toRgba8(), haylen::math::Color::black().toRgba8());
    EXPECT_EQ(getFixture().lua("ui.setForcedColors({canvas = '#000000'})"), R"(error: test:1: The forced colors of the UI need the color "canvasText".)");
}

// A scene that mounts a GUI naming a color of the palette of a theme and switches to that theme through a transition in its `enter` hook draws the GUI in the theme from its first frame.
TEST_F(StyleTest, DrawsThePaletteOfAThemeThatTheSameUpdateSwitchesTo) {
    // clang-format off
    getFixture().runLua(R"(
        ui = require('haylen.ui')
        scene = require('haylen.scene')
        scene.push({enter = function(self)
            self.gui = ui.mount(ui.row{id = 'box', width = 100, height = 100, style = {background = 'palette.brand'}}, {placement = 'screen', owner = self})
            ui.addTheme({name = 'brand', palette = {brand = '#FF00C800'}}, 'dark')
            ui.setTheme('brand', {transition = {duration = 'motion.medium', easing = 'motion.emphasized'}})
        end})
    )");
    // clang-format on
    frames(1);
    EXPECT_EQ(getEngine().getError(), nullptr);
    EXPECT_TRUE(getUi().isThemeMoving());
    EXPECT_TRUE(drawsColor(haylen::math::Color::fromRgba8(0, 200, 0)));

    frames(60);
    EXPECT_FALSE(getUi().isThemeMoving());
    EXPECT_EQ(getEngine().getError(), nullptr);
    EXPECT_TRUE(drawsColor(haylen::math::Color::fromRgba8(0, 200, 0)));
}

// A style that changes moves through its transition, and the layout motion and the shared elements of nodes take their properties from Lua.
TEST_F(StyleTest, MovesStylesThroughTransitionsFromLua) {
    const haylen::math::Color blue = haylen::math::Color::fromRgba8(0, 0, 200);
    const haylen::math::Color green = haylen::math::Color::fromRgba8(0, 200, 0);
    getFixture().runLua("ui = require('haylen.ui') linear = {duration = 0.2, easing = {0, 0, 1, 1}} gui = ui.mount(ui.column{id = 'list', padding = 100, animateLayout = true, ui.button{id = 'go', text = 'Go', transitionId = 'hero', style = {background = '#FF0000C8', transition = linear}}}, {placement = 'screen'})");
    frames(2);
    EXPECT_TRUE(drawsColor(blue));

    getFixture().runLua("gui:setStyle('go', {background = '#FF00C800', transition = linear})");
    frames(4);
    EXPECT_FALSE(drawsColor(blue));
    EXPECT_FALSE(drawsColor(green));
    frames(30);
    EXPECT_TRUE(drawsColor(green));

    EXPECT_EQ(getFixture().lua("return gui:get('list').animateLayout"), "true");
    EXPECT_EQ(getFixture().lua("return gui:get('go').transitionId"), "hero");
    EXPECT_EQ(getFixture().lua("gui:setStyle('go', {transition = 'motion.slow'})"), R"(error: test:1: The property "style.transition" of a "button" must name a duration of the theme such as "motion.short", "motion.medium" or "motion.long", or a spring of the theme such as "motion.snappy" or "motion.bouncy".)");
    EXPECT_EQ(getFixture().lua("gui:setStyle('go', {transition = {spring = 'motion.snappy', duration = 0.2}})"), R"(error: test:1: The property "style.transition" of a "button" takes a "duration" and an "easing", or a "spring", which has no duration of its own.)");
    EXPECT_EQ(getFixture().lua("gui:setStyle('go', {transform = {scale = 2, scaleX = 1}})"), R"(error: test:1: The property "style.transform" of a "button" takes either "scale" or "scaleX" and "scaleY".)");
    EXPECT_EQ(getFixture().lua("gui:set('list', {animateLayout = 'fast'})"), R"(error: test:1: The property "animateLayout" of a "column" must name a duration of the theme such as "motion.short", "motion.medium" or "motion.long", or a spring of the theme such as "motion.snappy" or "motion.bouncy".)");
}

// A node takes its look to appear from and to disappear to from Lua: a new node fades in, and a node that its GUI replaces stays drawn while it fades out.
TEST_F(StyleTest, AppearsAndDisappearsFromLua) {
    // clang-format off
    getFixture().runLua(R"(
        ui = require('haylen.ui')
        linear = {duration = 0.2, easing = {0, 0, 1, 1}}
        gui = ui.mount(ui.column{id = 'list', padding = 100,
            ui.label{id = 'new', text = 'Arriving', style = {transition = linear, appear = {opacity = 0}}},
            ui.label{id = 'old', text = 'Leaving', style = {transition = linear, disappear = {opacity = 0, transform = {translateX = 40}}}}
        }, {placement = 'screen'})
    )");
    // clang-format on
    frames(3);
    const float arriving = getTextAlpha("Arriving");
    EXPECT_GT(arriving, 0.0F);
    EXPECT_LT(arriving, 0.5F);
    frames(30);
    EXPECT_FLOAT_EQ(getTextAlpha("Arriving"), 1.0F);

    getFixture().runLua("gui:replaceChildren('list', {ui.label{id = 'new', text = 'Arriving'}})");
    frames(3);
    const float leaving = getTextAlpha("Leaving");
    EXPECT_GT(leaving, 0.5F);
    EXPECT_LT(leaving, 1.0F);
    frames(30);
    EXPECT_LT(getTextAlpha("Leaving"), 0.0F);

    EXPECT_EQ(getFixture().lua("gui:setStyle('new', {appear = 0})"), R"(error: test:1: The property "style.appear" of a "label" must be a table of the style values the node moves from as it appears or to as it disappears.)");
    EXPECT_EQ(getFixture().lua("gui:setStyle('new', {disappear = {opacity = 0, transition = linear}})"), R"(error: test:1: The property "style.disappear.transition" of a "label" is not a style value that a node appears from or disappears to.)");
}

TEST_F(StyleTest, ShowsTheCursorOfTheNodeUnderThePointer) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "label", "id": "link", "text": "Open the map", "cursor": "pointingHand"}, {"kind": "label", "id": "plain", "text": "Plain"}]})");
    pointer(haylen::platform::Event::Type::MouseMove, getBounds(*gui, "link").getCenter());
    frames(2);
    EXPECT_EQ(getFixture().device().getCursor(), haylen::platform::Window::Cursor::PointingHand);
    pointer(haylen::platform::Event::Type::MouseMove, getBounds(*gui, "plain").getCenter());
    frames(2);
    EXPECT_EQ(getFixture().device().getCursor(), haylen::platform::Window::Cursor::Default);
}

} // namespace haylen::lua::ui
