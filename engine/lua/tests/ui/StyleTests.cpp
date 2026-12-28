#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <string>

#include "haylen/2d/graphics/DrawList2D.hpp"
#include "haylen/2d/graphics/Shape2D.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/ui/Theme.hpp"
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

    // Tells whether a shape, a text or an image the GUIs drew in the last frame has the color.
    [[nodiscard]] bool drawsColor(haylen::math::Color color) {
        const std::uint32_t packed = color.toRgba8();
        const haylen::ui::DrawListPlayer::Drawn drawn = inspect(getUi());
        const bool shape = std::ranges::any_of(drawn.shapes, [packed](const haylen::graphics2d::Shape2D& candidate) { return candidate.color.toRgba8() == packed; });
        const bool text = std::ranges::any_of(drawn.texts, [packed](const haylen::ui::DrawListPlayer::DrawnText& candidate) { return candidate.style.color.toRgba8() == packed; });
        const bool image = std::ranges::any_of(drawn.images, [packed](const haylen::graphics2d::DrawList2D::Image& candidate) { return candidate.tint.toRgba8() == packed; });
        return shape || text || image;
    }
};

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

} // namespace haylen::lua::ui
