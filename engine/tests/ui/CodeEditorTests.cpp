#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "haylen/core/Json.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/TextInput.hpp"
#include "haylen/text/ColorRun.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/paint/DrawListPlayer.hpp"
#include "runtime/headless/TextInput.hpp"
#include "support/AllocationTracker.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

class CodeEditorTest : public ::testing::Test, public test::UiFixture {
  protected:
    std::shared_ptr<Gui> mountEditor(const core::Json& editor) {
        core::Json node = editor;
        node["kind"] = "codeEditor";
        node["id"] = "editor";
        node["width"] = 600;
        node["height"] = 400;
        return mount(core::Json{{"kind", "column"}, {"children", core::Json::array({node})}}.dump());
    }

    void run(Gui& gui, std::string_view name, const core::Json& arguments = core::Json::object()) {
        gui.command(getUi().getContext(), "editor", name, arguments);
        frames(2);
    }

    [[nodiscard]] std::string getValue(const Gui& gui) {
        const std::optional<core::Json> properties = gui.getProperties("editor");
        EXPECT_TRUE(properties.has_value());
        return properties ? properties->at("value").get<std::string>() : std::string();
    }

    [[nodiscard]] math::Color getColor(Theme::Color role) {
        return getUi().getContext().getColor(role);
    }

    // The shapes of the last frame that fill in a color, or that only outline in it.
    [[nodiscard]] std::size_t countShapes(math::Color color, bool outlined) {
        const DrawListPlayer::Drawn drawn = inspect(getUi());
        return static_cast<std::size_t>(std::ranges::count_if(drawn.shapes, [&](const graphics2d::Shape& shape) { return outlined ? shape.borderColor == color && shape.color.a == 0.0F : shape.color == color; }));
    }
};

// The tokens of the language that the extension of the document names take the colors of the theme, and the property `language` names other rules.
TEST_F(CodeEditorTest, ColorsTheTokensOfItsLanguage) {
    auto gui = mountEditor({{"document", "main.lua"}, {"value", "local x = 'hi' -- note"}});
    frames(3);
    const DrawListPlayer::DrawnText lua = findDrawnText(getUi(), "local x = 'hi' -- note");
    EXPECT_NE(std::ranges::find(lua.colors, text::ColorRun{.begin = 0, .end = 5, .color = getColor(Theme::Color::CodeKeyword)}), lua.colors.end());
    EXPECT_NE(std::ranges::find(lua.colors, text::ColorRun{.begin = 10, .end = 14, .color = getColor(Theme::Color::CodeString)}), lua.colors.end());
    EXPECT_NE(std::ranges::find(lua.colors, text::ColorRun{.begin = 15, .end = 22, .color = getColor(Theme::Color::CodeComment)}), lua.colors.end());

    gui->set("editor", {{"document", "notes.txt"}, {"value", "{\"key\": true}"}});
    frames(3);
    EXPECT_TRUE(findDrawnText(getUi(), "{\"key\": true}").colors.empty());

    gui->set("editor", {{"language", "json"}});
    frames(3);
    const DrawListPlayer::DrawnText json = findDrawnText(getUi(), "{\"key\": true}");
    EXPECT_NE(std::ranges::find(json.colors, text::ColorRun{.begin = 1, .end = 6, .color = getColor(Theme::Color::CodeProperty)}), json.colors.end());
}

// A new line keeps the indentation and moves the closer of an empty pair to a line of its own, brackets close themselves and a backspace between an empty pair removes both.
TEST_F(CodeEditorTest, TypesCode) {
    auto gui = mountEditor({{"value", ""}});
    run(*gui, "focus");
    type(U"f(");
    key(input::Key::Enter);
    EXPECT_EQ(getValue(*gui), "f(\n    \n)");

    type(U"[");
    EXPECT_EQ(getValue(*gui), "f(\n    []\n)");
    key(input::Key::Backspace);
    EXPECT_EQ(getValue(*gui), "f(\n    \n)");

    gui->set("editor", {{"value", ""}, {"pairs", false}, {"indent", 2}});
    frames(2);
    type(U"g(");
    key(input::Key::Enter);
    EXPECT_EQ(getValue(*gui), "g(\n  ");
}

// The native field of the platform types one character at a time, and the editor follows a new line with its indentation.
TEST_F(CodeEditorTest, FollowsTheNativeField) {
    getFixture().device().setNativeTextInput(true);
    auto gui = mountEditor({{"value", "f()"}});
    frames(2);
    run(*gui, "focus");
    platform::headless::TextInput& input = getFixture().device().getPlatformTextInput();
    ASSERT_TRUE(input.isEditing());
    ASSERT_FALSE(input.getPublished().empty());

    const platform::TextInput::Field published = input.getPublished().back();
    getEngine().handleEvent({.type = platform::Event::Type::TextEdited, .textEdit = {.field = published.id, .revision = published.revision, .text = "f(\n)", .selectionStart = 3, .selectionEnd = 3}});
    frames(2);
    EXPECT_EQ(getValue(*gui), "f(\n    \n)");
}

// The bracket after the caret and the one that matches it get outlines, which a bracket inside a string never takes.
TEST_F(CodeEditorTest, OutlinesTheBracketThatMatches) {
    auto gui = mountEditor({{"document", "main.lua"}, {"value", "f(\"(\")"}, {"brackets", false}});
    run(*gui, "focus");
    key(input::Key::Right);
    frames(2);
    const math::Color outline = getColor(Theme::Color::BorderStrong);
    EXPECT_EQ(countShapes(outline, true), 0U);

    gui->set("editor", {{"brackets", true}});
    frames(2);
    EXPECT_EQ(countShapes(outline, true), 2U);
}

// The marks of the lines show in the lane of the gutter, and a press on the gutter reports its line.
TEST_F(CodeEditorTest, MarksTheLinesAndReportsPressesOnTheGutter) {
    auto gui = mountEditor({{"value", "a\nb\nc"}, {"markers", core::Json::array({{{"line", 2}, {"kind", "warning"}}, {{"line", 3}}})}});
    frames(2);
    EXPECT_EQ(countShapes(getColor(Theme::Color::Warning), false), 1U);
    EXPECT_EQ(countShapes(getColor(Theme::Color::Danger), false), 1U);
    EXPECT_EQ(gui->getProperties("editor")->at("markers"), (core::Json::array({{{"line", 2}, {"kind", "warning"}}, {{"line", 3}, {"kind", "breakpoint"}}})));

    const DrawListPlayer::DrawnText number = findDrawnText(getUi(), "2");
    click({number.origin.x + 1.0F, number.origin.y + 2.0F});
    EXPECT_EQ(findLastEvent("gutter").value, (core::Json{{"line", 2}}));
    EXPECT_EQ(getValue(*gui), "a\nb\nc");
}

// The language and the marks refuse what they cannot read with a sentence that names the property.
TEST_F(CodeEditorTest, RefusesALanguageItDoesNotKnow) {
    auto gui = mountEditor({});
    EXPECT_THROW(gui->set("editor", {{"language", "cobol"}}), std::invalid_argument);
    EXPECT_THROW(gui->set("editor", {{"markers", core::Json::array({{{"line", 0}}})}}), std::invalid_argument);
    EXPECT_THROW(gui->set("editor", {{"markers", core::Json::array({{{"line", 1}, {"kind", "note"}}})}}), std::invalid_argument);
}

// A frame that draws the colored lines, the marks and the brackets that the frame before drew allocates nothing.
TEST_F(CodeEditorTest, DrawsHighlightedCodeWithoutAllocating) {
    std::string source;
    for (int line = 0; line < 2000; ++line) {
        source += "(value + call(\"text\", 1)) -- note\n";
    }

    auto gui = mountEditor({{"document", "main.lua"}, {"value", source}, {"markers", core::Json::array({{{"line", 1}}, {{"line", 2}, {"kind", "error"}}})}});
    run(*gui, "focus");
    frames(30);
    ASSERT_EQ(countShapes(getColor(Theme::Color::BorderStrong), true), 2U);

    const test::AllocationTracker tracker;
    frames(10);
    EXPECT_EQ(tracker.getTotal(), 0U);
}

} // namespace haylen::ui
