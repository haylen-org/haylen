#include <gtest/gtest.h>

#include <algorithm>
#include <deque>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/2d/graphics/Shape2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/Utf8.hpp"
#include "haylen/localization/Catalog.hpp"
#include "haylen/text/FontFamily.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "haylen/text/TrueTypeFont.hpp"
#include "haylen/ui/Backend.hpp"
#include "support/FontCollection.hpp"
#include "support/UiFixture.hpp"
#include "ui/editing/TextFieldLayout.hpp"

namespace haylen::ui {

class RightToLeftTest : public ::testing::Test {
  protected:
    [[nodiscard]] std::shared_ptr<text::Font> load(const std::string& name) {
        return std::make_shared<text::TrueTypeFont>(ui.getEngine().getGraphics(), test::FontCollection::read(name));
    }

    // Each layout reads its code points from storage of its own that the test keeps.
    [[nodiscard]] TextFieldLayout lay(const std::string& value) {
        return {family->layout(value, {.size = 30.0F}), codePoints.emplace_back(core::Utf8::decode(value))};
    }

    [[nodiscard]] int getCaret() {
        const auto& published = ui.getFixture().device().getPlatformTextInput().getPublished();
        if (published.empty()) {
            throw std::runtime_error("The field published no state to the text input of the platform.");
        }

        return published.back().selectionEnd;
    }

    test::UiFixture ui;
    std::deque<std::u32string> codePoints;
    std::shared_ptr<text::FontFamily> family = std::make_shared<text::FontFamily>(text::FontFamily::Faces{.regular = ui.getEngine().getService<text::FontLibrary>().getDefaultFont(), .fallbacks = {load("noto-sans-hebrew-regular.ttf"), load("noto-sans-devanagari-regular.ttf")}});
};

// Right-to-left text starts at the right, so the caret before its first letter stands at the right end and the left arrow moves it forward, while the left-to-right run inside keeps its own order.
TEST_F(RightToLeftTest, PlacesTheCaretOnTheRightClusterOfRightToLeftText) {
    const TextFieldLayout field = lay("שלום abc");
    const text::Layout& laid = field.getLayout();
    ASSERT_TRUE(laid.lines[0].rightToLeft);
    const float right = std::ranges::max(laid.characters, {}, [](const text::Layout::Character& character) { return character.box.getRight(); }).box.getRight();
    const float left = std::ranges::min(laid.characters, {}, [](const text::Layout::Character& character) { return character.box.x; }).box.x;
    EXPECT_NEAR(field.getCaret({0}).x, right, 0.5F);
    EXPECT_NEAR(field.getCaret({8}).x, left, 0.5F);
    EXPECT_GT(field.getCaret({1}).x, field.getCaret({2}).x);
    EXPECT_LT(field.getCaret({5}).x, field.getCaret({6}).x);

    EXPECT_EQ(field.moveAcross({0}, false).position, 1U);
    EXPECT_EQ(field.moveAcross({1}, true).position, 0U);
    EXPECT_EQ(field.moveAcross({8}, false).position, 8U);
    EXPECT_EQ(field.hitTest({left - 20.0F, 10.0F}).position, 8U);
    EXPECT_EQ(field.hitTest({right + 20.0F, 10.0F}).position, 0U);
    EXPECT_EQ(field.hitTest({field.getCaret({2}).x + 1.0F, 10.0F}).position, 2U);

    // A selection across the change of direction covers two runs apart on screen.
    std::vector<math::Rect2D> boxes;
    field.getSelection(2, 7, boxes);
    EXPECT_EQ(boxes.size(), 2U);
    EXPECT_EQ(field.getWord(6), (std::pair<std::size_t, std::size_t>{5, 8}));

    // A Devanagari conjunct with its vowel sign is one cluster, so the caret never stops inside it.
    const TextFieldLayout conjunct = lay("क्षि क");
    EXPECT_EQ(conjunct.moveAcross({0}, true).position, 4U);
    EXPECT_EQ(conjunct.hitTest({conjunct.getCaret({0}).x + 2.0F, 10.0F}).position, 0U);
}

// A text field of a right-to-left node lines its text up on the right, a press left of the text puts the caret at its end, and the arrow keys move the caret on screen.
TEST_F(RightToLeftTest, MovesTheCaretOfARightToLeftFieldOnScreen) {
    auto gui = ui.mount(R"({"kind": "column", "direction": "rightToLeft", "padding": 20, "children": [{"kind": "textField", "id": "name", "value": "שלום", "width": 400}]})");
    const math::Rect2D bounds = ui.getBounds(*gui, "name");
    ui.click({bounds.x + 30.0F, bounds.getCenter().y});
    EXPECT_EQ(getCaret(), 4);

    ui.key(input::Key::Right);
    EXPECT_EQ(getCaret(), 3);
    ui.key(input::Key::Right);
    ui.key(input::Key::Right);
    ui.key(input::Key::Right);
    EXPECT_EQ(getCaret(), 0);
    ui.key(input::Key::Left);
    EXPECT_EQ(getCaret(), 1);

    ui.click({bounds.getRight() - 12.0F, bounds.getCenter().y});
    EXPECT_EQ(getCaret(), 0);
}

// A right-to-left UI places rows from the right, lines start and end up on the other sides and grows sliders toward the left, and the automatic direction follows the language.
TEST_F(RightToLeftTest, MirrorsLayoutsInARightToLeftUi) {
    // clang-format off
    const std::string tree = R"({"kind": "column", "width": 600, "children": [
        {"kind": "row", "id": "row", "gap": 10, "children": [{"kind": "button", "id": "first", "text": "One"}, {"kind": "button", "id": "second", "text": "Two"}]},
        {"kind": "button", "id": "start", "text": "Start", "align": "start"},
        {"kind": "slider", "id": "slider", "width": 300, "value": 0.2}
    ]})";
    // clang-format on
    auto plain = ui.mount(tree);
    EXPECT_LT(ui.getBounds(*plain, "first").x, ui.getBounds(*plain, "second").x);
    const float startX = ui.getBounds(*plain, "start").x;
    ui.getUi().unmount(*plain);

    ui.getUi().setDirection(text::Direction::RightToLeft);
    auto mirrored = ui.mount(tree);
    EXPECT_GT(ui.getBounds(*mirrored, "first").x, ui.getBounds(*mirrored, "second").x);
    EXPECT_GT(ui.getBounds(*mirrored, "start").x, startX);

    // The slider stretches by default, and its own width leaves it at the start of the column, on the right.
    EXPECT_EQ(ui.getBounds(*mirrored, "slider").getRight(), ui.getBounds(*mirrored, "first").getRight());

    // A press near the left end of a right-to-left slider picks a value near its maximum.
    const math::Rect2D slider = ui.getBounds(*mirrored, "slider");
    ui.click({slider.x + 12.0F, slider.getCenter().y});
    EXPECT_GT(ui.findLastEvent("change").value.at("value").get<double>(), 0.8);
    ui.getUi().unmount(*mirrored);

    // An automatic direction takes the one the current language declares.
    localization::Catalog& catalog = ui.getEngine().getService<localization::Catalog>();
    catalog.addTexts("en", core::JsonReader(core::Json::parse(R"({"hello": "Hello"})"), "locale/texts.json"));
    catalog.addTexts("ar", core::JsonReader(core::Json::parse(R"({"@direction": "rightToLeft", "hello": "مرحبا"})"), "locale/texts.json"));
    ui.getUi().setDirection(text::Direction::Auto);
    ui.frames();
    EXPECT_FALSE(ui.getUi().getContext().isRightToLeft());
    catalog.setLanguage("ar");
    ui.frames();
    EXPECT_TRUE(ui.getUi().getContext().isRightToLeft());
    EXPECT_EQ(ui.getUi().getContext().getLanguage(), "ar");
    auto localized = ui.mount(tree);
    EXPECT_GT(ui.getBounds(*localized, "first").x, ui.getBounds(*localized, "second").x);

    // A node with a direction of its own keeps it inside a right-to-left UI.
    auto island = ui.mount(R"({"kind": "row", "direction": "leftToRight", "gap": 10, "children": [{"kind": "button", "id": "first", "text": "One"}, {"kind": "button", "id": "second", "text": "Two"}]})");
    EXPECT_LT(ui.getBounds(*island, "first").x, ui.getBounds(*island, "second").x);
}

// The actions of a settings form line up to the end edge, which is the left one in a right-to-left UI, so the last action stands leftmost.
TEST_F(RightToLeftTest, LinesUpSettingsActionsToTheLeftEdge) {
    auto gui = ui.mount(R"({"kind": "column", "direction": "rightToLeft", "padding": 20, "children": [{"kind": "settingsActions", "id": "actions", "children": [{"kind": "button", "id": "cancel", "text": "Cancel"}, {"kind": "button", "id": "save", "text": "Save"}]}]})");
    ui.frames(2);
    const math::Rect2D actions = ui.getBounds(*gui, "actions");
    EXPECT_FLOAT_EQ(ui.getBounds(*gui, "save").x, actions.x);
    EXPECT_GT(ui.getBounds(*gui, "cancel").x, ui.getBounds(*gui, "save").getRight());
}

// A horizontal scroll of a right-to-left UI opens at the right end, where its first item lies, and scrolls to the left.
TEST_F(RightToLeftTest, OpensAHorizontalScrollAtItsRightEnd) {
    // clang-format off
    auto gui = ui.mount(R"({"kind": "column", "direction": "rightToLeft", "children": [{"kind": "scroll", "id": "shelf", "axis": "horizontal", "width": 400, "height": 100, "align": "start", "children": [
        {"kind": "row", "gap": 0, "children": [{"kind": "spacer", "id": "first", "width": 300}, {"kind": "spacer", "id": "second", "width": 300}, {"kind": "spacer", "id": "last", "width": 300}]}
    ]}]})");
    // clang-format on
    ui.frames(2);
    const math::Rect2D shelf = ui.getBounds(*gui, "shelf");
    EXPECT_EQ(ui.getBounds(*gui, "first").getRight(), shelf.getRight());

    gui->command(ui.getUi().getContext(), "shelf", "scrollTo", {{"node", "last"}, {"animated", false}});
    ui.frames(2);
    EXPECT_EQ(ui.getBounds(*gui, "last").x, shelf.x);
}

// The options of a horizontal radio group run from the right in a right-to-left UI, so a click near the right end picks the first option.
TEST_F(RightToLeftTest, RunsHorizontalRadioOptionsFromTheRight) {
    auto gui = ui.mount(R"({"kind": "column", "direction": "rightToLeft", "padding": 20, "children": [{"kind": "radioGroup", "id": "speed", "horizontal": true, "align": "stretch", "items": [{"id": "slow", "text": "Slow"}, {"id": "fast", "text": "Fast"}], "selected": "fast"}]})");
    ui.frames(2);
    const math::Rect2D group = ui.getBounds(*gui, "speed");
    ui.click({group.getRight() - 10.0F, group.getCenter().y});
    EXPECT_EQ(ui.findLastEvent("change").value, (core::Json{{"selected", "slow"}}));
}

// The count of a slot stands on a dark pill in its bottom corner on the end side, which is the left one in a right-to-left UI, as far from the edges as on the right in a left-to-right one.
TEST_F(RightToLeftTest, PutsTheCountOfASlotInTheLeftCorner) {
    auto gui = ui.mount(R"({"kind": "column", "direction": "rightToLeft", "padding": 20, "children": [{"kind": "slotGrid", "id": "bag", "align": "start", "columns": 1, "slotSize": 100, "slots": [{"id": "potion", "count": 3}]}]})");
    ui.frames(2);
    const DrawListPlayer::Drawn drawn = ui.getUi().getBackend().inspect();
    const Theme& theme = ui.getUi().getTheme();
    const std::vector<graphics2d::Shape2D>& shapes = drawn.shapes;
    const auto pill = std::ranges::find_if(shapes, [&theme](const graphics2d::Shape2D& shape) { return shape.color == theme.getColor(Theme::Color::Tooltip); });
    ASSERT_NE(pill, shapes.end());
    const math::Rect2D bag = ui.getBounds(*gui, "bag");
    const float inset = theme.getMetric(Theme::Metric::BorderWidth) * 2.0F;
    EXPECT_FLOAT_EQ(pill->bounds.x, bag.x + inset);
    EXPECT_FLOAT_EQ(pill->bounds.getBottom(), bag.getBottom() - inset);

    const std::vector<DrawListPlayer::DrawnText>& texts = drawn.texts;
    const auto count = std::ranges::find_if(texts, [](const DrawListPlayer::DrawnText& text) { return text.content == "3"; });
    ASSERT_NE(count, texts.end());
    EXPECT_GT(count->origin.x, pill->bounds.x);
    EXPECT_LT(count->origin.x, pill->bounds.getCenter().x);
}

} // namespace haylen::ui
