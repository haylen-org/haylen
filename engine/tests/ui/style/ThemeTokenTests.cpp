#include <gtest/gtest.h>

#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/2d/graphics/Shape2D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/SystemColors.hpp"
#include "haylen/platform/TextInput.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/Ui.hpp"
#include "runtime/headless/TextInput.hpp"
#include "support/EngineFixture.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

class ThemeTokenTest : public ::testing::Test, public test::UiFixture {
  protected:
    static constexpr math::Color kRed = math::Color::fromRgba8(200, 0, 0);
    static constexpr math::Color kGreen = math::Color::fromRgba8(0, 200, 0);

    [[nodiscard]] static math::Color getBackground(const Gui& gui, std::string_view id) {
        return getComponent(gui, id).getStyle().getNode().box.background.color;
    }

    [[nodiscard]] static std::optional<math::Insets> getPadding(const Gui& gui, std::string_view id) {
        return getComponent(gui, id).getStyle().getNode().padding;
    }

    // The boxes that the selection of the field being edited drew in the last frame, in the color of the selection of the theme.
    [[nodiscard]] std::vector<math::Rect2D> getSelectionBoxes() {
        const std::uint32_t selection = getUi().getTheme().getColor(Theme::Color::Selection).toRgba8();
        std::vector<math::Rect2D> boxes;
        for (const graphics2d::Shape2D& shape : inspect(getUi()).shapes) {
            if (shape.color.toRgba8() == selection) {
                boxes.push_back(shape.bounds);
            }
        }

        return boxes;
    }

    void addTheme(const std::string& json) {
        getUi().addTheme(getEngine(), core::JsonReader(core::Json::parse(json), "theme.json"));
    }

    [[nodiscard]] static Theme readTheme(const std::string& json) {
        return Theme::fromJson(core::JsonReader(core::Json::parse(json), "theme.json"), Theme::dark(), {});
    }
};

// A style that names a color of the palette and a space of the theme reads them from the theme on screen, so a switch of the theme moves them.
TEST_F(ThemeTokenTest, ResolvesTokenReferencesAndFollowsASwitch) {
    addTheme(R"({"name": "red", "palette": {"brand": "#FFC80000"}, "tokens": {"space": {"medium": 20}}})");
    addTheme(R"({"name": "green", "palette": {"brand": "#FF00C800"}, "tokens": {"space": {"medium": 30}}})");
    getUi().setTheme("red");
    auto gui = mount(R"({"kind": "stack", "children": [{"kind": "row", "id": "box", "width": 200, "height": 100, "style": {"background": "palette.brand", "padding": "space.medium"}}]})");
    frames(2);
    EXPECT_EQ(getBackground(*gui, "box").toRgba8(), kRed.toRgba8());
    ASSERT_TRUE(getPadding(*gui, "box").has_value());
    EXPECT_FLOAT_EQ(getPadding(*gui, "box")->top, 20.0F);

    getUi().setTheme("green");
    frames(2);
    EXPECT_EQ(getBackground(*gui, "box").toRgba8(), kGreen.toRgba8());
    ASSERT_TRUE(getPadding(*gui, "box").has_value());
    EXPECT_FLOAT_EQ(getPadding(*gui, "box")->left, 30.0F);
}

// A style that changes from one space of the theme to another moves the content of the node, as a change of a number does.
TEST_F(ThemeTokenTest, LaysOutAgainWhenAStyleNamesAnotherSpace) {
    auto gui = mount(R"({"kind": "row", "id": "box", "width": 200, "height": 100, "style": {"padding": "space.small"}, "children": [{"kind": "label", "id": "name", "text": "A"}]})");
    frames(2);
    const float narrow = getComponent(*gui, "name").getBounds().x;
    gui->set("box", {{"style", {{"padding", "space.large"}}}});
    frames(2);
    EXPECT_GT(getComponent(*gui, "name").getBounds().x, narrow);
}

// A switch that changes one color records the paint again only for the kinds of nodes that read it.
TEST_F(ThemeTokenTest, RepaintsOnlyTheKindsThatReadAChangedToken) {
    addTheme(R"({"name": "calm", "colors": {"danger": "#FFC80000"}})");
    addTheme(R"({"name": "alarm", "colors": {"danger": "#FF00C800"}})");
    getUi().setTheme("calm");
    // clang-format off
    auto gui = mount(R"({"kind": "stack", "children": [
        {"kind": "row", "id": "warning", "width": 100, "height": 100, "style": {"background": "danger"}},
        {"kind": "column", "id": "calm", "width": 100, "height": 100, "style": {"background": "success"}}
    ]})");
    // clang-format on
    frames(3);
    const std::uint64_t warning = getComponent(*gui, "warning").getPaintRecords();
    const std::uint64_t calm = getComponent(*gui, "calm").getPaintRecords();

    getUi().setTheme("alarm");
    frames(2);
    EXPECT_EQ(getBackground(*gui, "warning").toRgba8(), kGreen.toRgba8());
    EXPECT_GT(getComponent(*gui, "warning").getPaintRecords(), warning);
    EXPECT_EQ(getComponent(*gui, "calm").getPaintRecords(), calm);
}

// A transition moves every value between the two themes and ends on the values of the new theme exactly.
TEST_F(ThemeTokenTest, EndsAnAnimatedSwitchOnTheExactValuesOfTheNewTheme) {
    addTheme(R"({"name": "red", "colors": {"accent": "#FFC80000"}, "metrics": {"controlRadius": 4}})");
    addTheme(R"({"name": "green", "colors": {"accent": "#FF00C800"}, "metrics": {"controlRadius": 16}})");
    getUi().setTheme("red");
    frames(1);

    getUi().setTheme("green", {.duration = 0.5F, .easing = {.x1 = 0.0F, .y1 = 0.0F, .x2 = 1.0F, .y2 = 1.0F}});
    frames(8);
    ASSERT_TRUE(getUi().isThemeMoving());
    const math::Color between = getUi().getTheme().getColor(Theme::Color::Accent);
    EXPECT_NE(between.toRgba8(), kRed.toRgba8());
    EXPECT_NE(between.toRgba8(), kGreen.toRgba8());
    const float radius = getUi().getTheme().getMetric(Theme::Metric::ControlRadius);
    EXPECT_GT(radius, 4.0F);
    EXPECT_LT(radius, 16.0F);

    frames(60);
    EXPECT_FALSE(getUi().isThemeMoving());
    EXPECT_EQ(getUi().getTheme().getColor(Theme::Color::Accent), getUi().findTheme("green")->getColor(Theme::Color::Accent));
    EXPECT_EQ(getUi().getTheme().getMetric(Theme::Metric::ControlRadius), 16.0F);
}

// A theme read again from its file takes the place of the theme on screen while the focus and the scroll of every GUI stay where they were.
TEST_F(ThemeTokenTest, KeepsTheFocusAndTheScrollWhenTheThemeReloads) {
    addTheme(R"({"name": "edited", "colors": {"accent": "#FFC80000"}})");
    getUi().setTheme("edited");
    auto gui = mount(R"({"kind": "scroll", "id": "list", "width": 400, "height": 300, "children": [{"kind": "column", "id": "content", "children": [{"kind": "button", "id": "first", "text": "First", "autofocus": true}, )" + labels(60) + R"(]}]})");
    frames(2);
    wheel(getBounds(*gui, "list").getCenter(), -2.0F);
    frames(60);
    const float scrolled = getBounds(*gui, "content").y;
    ASSERT_TRUE(isFocused(*gui, "first"));

    addTheme(R"({"name": "edited", "colors": {"accent": "#FF00C800"}})");
    frames(2);
    EXPECT_EQ(getUi().getTheme().getColor(Theme::Color::Accent).toRgba8(), kGreen.toRgba8());
    EXPECT_TRUE(isFocused(*gui, "first"));
    EXPECT_EQ(getBounds(*gui, "content").y, scrolled);
}

// A theme read again from its file keeps the field being edited with the range of its text that the person selected, which it still shows and hands the platform.
TEST_F(ThemeTokenTest, KeepsTheSelectionOfAFieldWhenTheThemeReloads) {
    getFixture().device().setNativeTextInput(true);
    platform::headless::TextInput& input = getFixture().device().getPlatformTextInput();
    addTheme(R"({"name": "edited", "colors": {"accent": "#FFC80000", "selection": "#803366CC"}})");
    getUi().setTheme("edited");
    auto gui = mount(R"({"kind": "column", "padding": 40, "children": [{"kind": "textField", "id": "name", "value": "Hello world", "width": 300}]})");
    frames(2);
    gui->command(getUi().getContext(), "name", "focus", core::Json::object());
    frames(2);
    ASSERT_TRUE(input.isEditing());
    ASSERT_FALSE(input.getPublished().empty());
    const platform::TextInput::Field field = input.getPublished().back();
    platform::Event edit;
    edit.type = platform::Event::Type::TextEdited;
    edit.textEdit = {.field = field.id, .revision = field.revision, .text = "Hello world", .selectionStart = 6, .selectionEnd = 11};
    getEngine().handleEvent(edit);
    frames(2);
    const std::vector<math::Rect2D> selected = getSelectionBoxes();
    ASSERT_FALSE(selected.empty());

    addTheme(R"({"name": "edited", "colors": {"accent": "#FF00C800", "selection": "#803366CC"}})");
    frames(2);
    EXPECT_EQ(getUi().getTheme().getColor(Theme::Color::Accent).toRgba8(), kGreen.toRgba8());
    EXPECT_TRUE(isFocused(*gui, "name"));
    EXPECT_TRUE(input.isEditing());
    EXPECT_EQ(getSelectionBoxes(), selected);

    // The field still answers the edits of the native field from the range it kept, so typing replaces the selected word.
    edit.textEdit = {.field = field.id, .revision = field.revision, .text = "Hello there", .selectionStart = 11, .selectionEnd = 11};
    getEngine().handleEvent(edit);
    frames(2);
    const std::optional<core::Json> properties = gui->getProperties("name");
    ASSERT_TRUE(properties.has_value());
    EXPECT_EQ(properties->at("value"), "Hello there");
}

// A node with a bound on the text scale keeps its text at that bound however large the text of the system grows, while the text of other nodes follows it.
TEST_F(ThemeTokenTest, BoundsTheTextScaleOfANode) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "label", "id": "free", "text": "Text"}, {"kind": "label", "id": "bounded", "text": "Text", "maxTextScale": 1}]})");
    frames(2);
    const float plain = getBounds(*gui, "bounded").height;
    getUi().setTextScale(2.0F);
    frames(2);
    EXPECT_GT(getBounds(*gui, "free").height, plain * 1.5F);
    EXPECT_FLOAT_EQ(getBounds(*gui, "bounded").height, plain);
}

// The density scales the metrics of the size of controls and the spaces between them, and a type step names its font, size, weight and slant.
TEST_F(ThemeTokenTest, ReadsTheTokensOfAThemeFile) {
    const Theme compact = readTheme(R"({"name": "compact", "tokens": {"density": "compact", "radius": {"small": 3}, "type": {"titleLarge": {"size": 40, "weight": 700}}, "elevation": {"2": {"key": {"y": 4, "blur": 8, "opacity": 0.3}, "tint": 0.1}}}})");
    const Theme standard = Theme::dark();
    EXPECT_LT(compact.getMetric(Theme::Metric::ControlHeight), standard.getMetric(Theme::Metric::ControlHeight));
    EXPECT_EQ(compact.getMetric(Theme::Metric::ControlRadius), standard.getMetric(Theme::Metric::ControlRadius));
    EXPECT_EQ(compact.getLength(Theme::Length::RadiusSmall), 3.0F);
    EXPECT_EQ(compact.getType(Theme::TypeRole::TitleLarge).size, 40.0F);
    EXPECT_TRUE(compact.getType(Theme::TypeRole::TitleLarge).isBold());
    ASSERT_TRUE(compact.getElevation(2).has_value());
    EXPECT_FLOAT_EQ(compact.getElevation(2)->key.y, 4.0F);

    EXPECT_THROW(static_cast<void>(readTheme(R"({"name": "wrong", "tokens": {"space": {"huge": 4}}})")), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(readTheme(R"({"name": "wrong", "colors": {"accent": "palette.missing"}})")), std::invalid_argument);
}

// Forced colors draw every color role of the theme in one of the colors the system forces, by the meaning of the role.
TEST_F(ThemeTokenTest, MapsTheColorRolesToTheForcedColorsOfTheSystem) {
    platform::SystemColors system;
    system.set(platform::SystemColors::Role::Canvas, math::Color::black());
    system.set(platform::SystemColors::Role::CanvasText, math::Color::white());
    system.set(platform::SystemColors::Role::Highlight, kGreen);
    Theme theme = Theme::dark();
    theme.applyForcedColors(system);
    EXPECT_EQ(theme.getColor(Theme::Color::Background), math::Color::black());
    EXPECT_EQ(theme.getColor(Theme::Color::Text), math::Color::white());
    EXPECT_EQ(theme.getColor(Theme::Color::Accent), kGreen);
}

// A share between the two themes moves colors in Oklab, so the middle of two colors of the same lightness keeps that lightness, and the ends are the themes themselves.
TEST_F(ThemeTokenTest, MovesBetweenTwoThemes) {
    const Theme from = readTheme(R"({"name": "from", "colors": {"accent": "#FFC80000"}, "tokens": {"space": {"large": 20}}})");
    const Theme to = readTheme(R"({"name": "to", "colors": {"accent": "#FF0000C8"}, "tokens": {"space": {"large": 40}}})");
    const Theme middle = Theme::lerp(from, to, 0.5F);
    EXPECT_FLOAT_EQ(middle.getLength(Theme::Length::SpaceLarge), 30.0F);
    EXPECT_NE(middle.getColor(Theme::Color::Accent), from.getColor(Theme::Color::Accent));
    EXPECT_EQ(Theme::lerp(from, to, 1.0F).getColor(Theme::Color::Accent), to.getColor(Theme::Color::Accent));
    EXPECT_EQ(Theme::lerp(from, to, 0.0F).getLength(Theme::Length::SpaceLarge), 20.0F);

    // A color of the palette that only one theme holds keeps its value at every share.
    const Theme plain = readTheme(R"({"name": "plain", "palette": {"shade": "#FF000000"}})");
    const Theme branded = readTheme(R"({"name": "branded", "palette": {"brand": "#FF00C800"}})");
    for (const float share : {0.0F, 0.25F, 0.75F}) {
        const Theme between = Theme::lerp(plain, branded, share);
        ASSERT_NE(between.findPaletteColor("brand"), nullptr);
        EXPECT_EQ(between.findPaletteColor("brand")->toRgba8(), kGreen.toRgba8());
        ASSERT_NE(between.findPaletteColor("shade"), nullptr);
        EXPECT_EQ(between.findPaletteColor("shade")->toRgba8(), math::Color::black().toRgba8());
    }

    const Theme::Changes changes = Theme::compare(from, to);
    EXPECT_TRUE(changes.tokens.has(Theme::Color::Accent));
    EXPECT_FALSE(changes.tokens.has(Theme::Color::Danger));
    EXPECT_TRUE(changes.tokens.getLayout().any());
}

} // namespace haylen::ui
