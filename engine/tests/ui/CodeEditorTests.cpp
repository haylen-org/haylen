#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "haylen/2d/graphics/DrawList2D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/TextInput.hpp"
#include "haylen/text/ColorRun.hpp"
#include "haylen/text/Direction.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/paint/DrawList.hpp"
#include "haylen/ui/paint/DrawListPlayer.hpp"
#include "runtime/headless/TextInput.hpp"
#include "support/AllocationTracker.hpp"
#include "support/Failure.hpp"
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

    // The bytes that the frames of an edit of one line allocate in a long document, once the line showed both of its texts before.
    [[nodiscard]] std::size_t measureEdit(std::string_view document) {
        std::string source;
        for (int line = 0; line < 200; ++line) {
            source += "local value = call(\"text\", 1) -- note\n";
        }

        stopRecording();
        auto gui = mountEditor({{"document", document}, {"value", source}, {"minimap", true}});
        run(*gui, "focus");
        frames(5);
        type(U"x");
        frames(5);
        for (const std::string_view name : {"undo", "redo", "undo"}) {
            run(*gui, name);
            frames(3);
        }

        gui->command(getUi().getContext(), "editor", "redo", core::Json::object());
        const test::AllocationTracker tracker;
        frames(3);
        const std::size_t allocated = tracker.getTotal();
        EXPECT_EQ(getValue(*gui).front(), 'x');
        getUi().unmount(*gui);
        frames(2);
        return allocated;
    }

    // The box of the minimap over the lines that show.
    [[nodiscard]] std::optional<math::Rect2D> findShownBox() {
        const math::Color muted = getColor(Theme::Color::TextMuted);
        const math::Color shade = muted.withAlpha(muted.a * 0.18F);
        const DrawListPlayer::Drawn drawn = inspect(getUi());
        const auto box = std::ranges::find_if(drawn.shapes, [&](const graphics2d::Shape2D& shape) { return shape.color == shade; });
        return box == drawn.shapes.end() ? std::nullopt : std::optional<math::Rect2D>(box->bounds);
    }

    // The shapes of the last frame that fill in a color, or that only outline in it.
    [[nodiscard]] std::size_t countShapes(math::Color color, bool outlined) {
        const DrawListPlayer::Drawn drawn = inspect(getUi());
        return static_cast<std::size_t>(std::ranges::count_if(drawn.shapes, [&](const graphics2d::Shape2D& shape) { return outlined ? shape.borderColor == color && shape.color.a == 0.0F : shape.color == color; }));
    }
};

// The tokens of the language that the extension of the document names take the colors of the theme, and the property `codeLanguage` names other rules.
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

    gui->set("editor", {{"codeLanguage", "json"}});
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

    // The undo of the system takes back the line and the indentation that the editor added to it as the one step that they were for the person.
    getEngine().handleEvent({.type = platform::Event::Type::TextAction, .textEdit = {.field = published.id}, .textAction = platform::TextInput::Action::Undo});
    frames(2);
    EXPECT_EQ(getValue(*gui), "f()");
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

// Code reads from left to right in every interface, with the numbers of its lines on the left, unless the app mirrors the editor itself.
TEST_F(CodeEditorTest, KeepsCodeFromLeftToRight) {
    getUi().setDirection(text::Direction::RightToLeft);
    auto gui = mountEditor({{"value", "alpha\nbeta"}});
    frames(3);
    EXPECT_LT(findDrawnText(getUi(), "2").origin.x, findDrawnText(getUi(), "beta").origin.x);

    gui->set("editor", {{"direction", "inherit"}});
    frames(3);
    EXPECT_GT(findDrawnText(getUi(), "2").origin.x, findDrawnText(getUi(), "beta").origin.x);
}

// A block folds by its indentation, the caret moves over the lines it hides, an edit outside it keeps it, and the command `unfold` shows its lines again.
TEST_F(CodeEditorTest, FoldsABlockByItsIndentation) {
    auto gui = mountEditor({{"value", "function f()\n    a()\n    b()\nend\nlast"}});
    run(*gui, "focus");
    run(*gui, "fold", {{"line", 1}});
    EXPECT_THROW(static_cast<void>(findDrawnText(getUi(), "    a()")), std::exception);
    EXPECT_NO_THROW(static_cast<void>(findDrawnText(getUi(), "end")));
    EXPECT_NO_THROW(static_cast<void>(findDrawnText(getUi(), "\u2026")));

    key(input::Key::Down);
    type(U"X");
    EXPECT_EQ(getValue(*gui), "function f()\n    a()\n    b()\nXend\nlast");
    frames(2);
    EXPECT_THROW(static_cast<void>(findDrawnText(getUi(), "    b()")), std::exception);

    run(*gui, "unfold", {{"line", 1}});
    EXPECT_NO_THROW(static_cast<void>(findDrawnText(getUi(), "    b()")));
}

// A region of the rules folds through the line that closes it, and a caret that lands inside a fold shows its lines again.
TEST_F(CodeEditorTest, FoldsARegionAndOpensItForTheCaret) {
    auto gui = mountEditor({{"document", "main.lua"}, {"value", "--[[\none\ntwo\n]]\nx = 1"}});
    run(*gui, "focus");
    run(*gui, "fold", {{"line", 1}});
    EXPECT_THROW(static_cast<void>(findDrawnText(getUi(), "two")), std::exception);
    EXPECT_THROW(static_cast<void>(findDrawnText(getUi(), "]]")), std::exception);
    EXPECT_NO_THROW(static_cast<void>(findDrawnText(getUi(), "x = 1")));

    run(*gui, "goToLine", {{"line", 3}});
    EXPECT_NO_THROW(static_cast<void>(findDrawnText(getUi(), "two")));
}

// Folding every block keeps the lines at the outermost level, and unfolding every block shows them all.
TEST_F(CodeEditorTest, FoldsEveryBlock) {
    auto gui = mountEditor({{"value", "a\n  b\n    c\n  d\ne\n  f"}});
    run(*gui, "foldAll");
    for (const std::string_view shown : {"a", "e"}) {
        EXPECT_NO_THROW(static_cast<void>(findDrawnText(getUi(), shown)));
    }

    for (const std::string_view folded : {"  b", "    c", "  d", "  f"}) {
        EXPECT_THROW(static_cast<void>(findDrawnText(getUi(), folded)), std::exception);
    }

    run(*gui, "unfoldAll");
    EXPECT_NO_THROW(static_cast<void>(findDrawnText(getUi(), "    c")));
}

// A diagnostic underlines its columns with a wave in the color of its severity, and its message follows the end of its line.
TEST_F(CodeEditorTest, UnderlinesDiagnosticsAndShowsTheirMessages) {
    const core::Json decorations = core::Json::array({{{"line", 1}, {"from", 7}, {"to", 11}, {"severity", "warning"}, {"message", "Unused value."}}, {{"line", 2}, {"severity", "hint"}, {"message", "Returns 3."}}});
    auto gui = mountEditor({{"value", "local value = 1\nreturn 3"}, {"decorations", decorations}});
    frames(2);
    const DrawListPlayer::Drawn drawn = inspect(getUi());
    const math::Color warning = getColor(Theme::Color::Warning);
    const auto waves = std::ranges::count_if(drawn.polylines, [&](const graphics2d::DrawList2D::Polyline& line) { return line.color == warning; });
    EXPECT_EQ(waves, 1);
    EXPECT_EQ(findDrawnText(getUi(), "Unused value.").style.color, getColor(Theme::Color::WarningText));
    EXPECT_EQ(findDrawnText(getUi(), "Returns 3.").style.color, getColor(Theme::Color::TextMuted));
    EXPECT_EQ(gui->getProperties("editor")->at("decorations"), decorations);
}

// The minimap shows every line of a long document in a lane at the end of the lines with a box over the lines that show, and a press in the lane scrolls the line under it to the middle of the area.
TEST_F(CodeEditorTest, ShowsAMinimapThatScrolls) {
    std::string source;
    for (int line = 1; line <= 200; ++line) {
        source += "local v" + std::to_string(line) + " = " + std::to_string(line) + "\n";
    }

    auto gui = mountEditor({{"document", "main.lua"}, {"value", source}, {"minimap", true}});
    frames(3);
    const std::optional<math::Rect2D> shown = findShownBox();
    ASSERT_TRUE(shown.has_value());
    EXPECT_GT(inspect(getUi()).shapes.size(), 200U);
    EXPECT_NO_THROW(static_cast<void>(findDrawnText(getUi(), "local v1 = 1")));

    click({shown->x + shown->width * 0.5F, shown->y + shown->height * 6.0F});
    frames(2);
    const std::optional<math::Rect2D> scrolled = findShownBox();
    ASSERT_TRUE(scrolled.has_value());
    EXPECT_GT(scrolled->y, shown->y);
    EXPECT_THROW(static_cast<void>(findDrawnText(getUi(), "local v1 = 1")), std::exception);
}

// Inline, the lines that only the document compared holds show in a gap above the lines that replace them on bands of the danger color, and the lines that the text adds or changes show on bands of the success color.
TEST_F(CodeEditorTest, ComparesInline) {
    auto gui = mountEditor({{"value", "a\nB\nc\nd"}, {"compare", {{"text", "a\nb\nc"}}}});
    frames(3);
    const DrawListPlayer::DrawnText removed = findDrawnText(getUi(), "b");
    const DrawListPlayer::DrawnText added = findDrawnText(getUi(), "B");
    EXPECT_FLOAT_EQ(removed.origin.x, added.origin.x);
    EXPECT_LT(removed.origin.y, added.origin.y);
    EXPECT_EQ(countShapes(getColor(Theme::Color::DangerBackground), false), 1U);
    EXPECT_EQ(countShapes(getColor(Theme::Color::SuccessBackground), false), 2U);
    EXPECT_EQ(gui->getProperties("editor")->at("compare"), (core::Json{{"text", "a\nb\nc"}, {"view", "inline"}}));

    gui->set("editor", {{"compare", false}});
    frames(2);
    EXPECT_THROW(static_cast<void>(findDrawnText(getUi(), "b")), std::exception);
    EXPECT_EQ(countShapes(getColor(Theme::Color::SuccessBackground), false), 0U);
}

// Long documents compare on the task pool, so the frame of a key never waits, and the line that the person types on shows as changed at once.
TEST_F(CodeEditorTest, ComparesLongDocumentsInTheBackground) {
    std::string before;
    std::string value;
    for (int line = 0; line < 2000; ++line) {
        before += "before " + std::to_string(line) + "\n";
        value += "after " + std::to_string(line) + "\n";
    }

    auto gui = mountEditor({{"value", "kept\n" + value}, {"compare", {{"text", "kept\n" + before}, {"view", "sideBySide"}}}});
    const auto shown = [this] { return countShapes(getColor(Theme::Color::SuccessBackground), false); };
    ASSERT_TRUE(getFixture().frameUntil([&] { return shown() > 0; }));
    run(*gui, "focus");
    const std::size_t bands = shown();
    type(U"x");
    EXPECT_EQ(shown(), bands + 1);

    key(input::Key::Backspace);
    EXPECT_TRUE(getFixture().frameUntil([&] { return shown() == bands; }));
}

// Side by side, the document compared shows in a lane before the gutter, each line beside the line it matches, and the lines it holds past a hunk of the text show in a gap of the text.
TEST_F(CodeEditorTest, ComparesSideBySide) {
    auto gui = mountEditor({{"value", "a\nB\nc"}, {"compare", {{"text", "a\nb\nx\nc"}, {"view", "sideBySide"}}}});
    frames(3);
    const DrawListPlayer::DrawnText before = findDrawnText(getUi(), "b");
    const DrawListPlayer::DrawnText after = findDrawnText(getUi(), "B");
    const DrawListPlayer::DrawnText extra = findDrawnText(getUi(), "x");
    EXPECT_LT(before.origin.x, after.origin.x);
    EXPECT_FLOAT_EQ(before.origin.y, after.origin.y);
    EXPECT_FLOAT_EQ(extra.origin.x, before.origin.x);
    EXPECT_GT(extra.origin.y, after.origin.y);
    EXPECT_EQ(countShapes(getColor(Theme::Color::DangerBackground), false), 2U);
    EXPECT_EQ(countShapes(getColor(Theme::Color::SuccessBackground), false), 1U);

    run(*gui, "focus");
    key(input::Key::End);
    type(U"!");
    frames(2);
    EXPECT_FLOAT_EQ(findDrawnText(getUi(), "a!").origin.y, findDrawnText(getUi(), "a").origin.y);
    EXPECT_EQ(countShapes(getColor(Theme::Color::SuccessBackground), false), 2U);
}

// The language, the marks, the decorations, the comparison and the folds refuse what they cannot read with a sentence that names the property or the command.
TEST_F(CodeEditorTest, RefusesWhatItCannotRead) {
    auto gui = mountEditor({});
    EXPECT_EQ(test::Failure::describe([&] { gui->set("editor", {{"codeLanguage", "cobol"}}); }), "The property \"codeLanguage\" of a \"codeEditor\" names the built-in rules \"lua\", \"json\" or \"shader\", or is a table of rules.");
    EXPECT_EQ(test::Failure::describe([&] { gui->set("editor", {{"markers", core::Json::array({{{"line", 0}}})}}); }), "The property \"markers\" of a \"codeEditor\" takes the number of a line from 1 in \"line\" of every mark.");
    EXPECT_EQ(test::Failure::describe([&] { gui->set("editor", {{"markers", core::Json::array({{{"line", 1}, {"kind", "note"}}})}}); }), "The property \"markers\" of a \"codeEditor\" takes \"breakpoint\", \"bookmark\", \"error\", \"warning\" or \"information\" in \"kind\" of every mark.");
    EXPECT_EQ(test::Failure::describe([&] { gui->set("editor", {{"decorations", core::Json::array({{{"line", 1}, {"from", 3}}})}}); }), "The property \"decorations\" of a \"codeEditor\" takes both \"from\" and \"to\" of a decoration, with \"to\" from \"from\" on, or neither.");
    EXPECT_EQ(test::Failure::describe([&] { run(*gui, "fold", {{"line", 0}}); }), "The \"fold\" command of a \"codeEditor\" takes a table with \"line\", the number of a line from 1.");
    EXPECT_EQ(test::Failure::describe([&] { gui->set("editor", {{"compare", {{"text", "a"}, {"view", "split"}}}}); }), "The property \"compare\" of a \"codeEditor\" must be a table such as {text = 'the text before', view = 'sideBySide'}, with the view \"inline\" or \"sideBySide\", or false.");
    EXPECT_EQ(test::Failure::describe([&] { gui->set("editor", {{"compare", {{"view", "inline"}}}}); }), "The property \"compare\" of a \"codeEditor\" must be a table such as {text = 'the text before', view = 'sideBySide'}, with the view \"inline\" or \"sideBySide\", or false.");
}

// A frame that draws the colored lines, the marks, the brackets and the minimap that the frame before drew allocates nothing.
TEST_F(CodeEditorTest, DrawsHighlightedCodeWithoutAllocating) {
    std::string source;
    // Each frame highlights at least 16 lines however slow the machine is, so the 30 frames before the count finish the document.
    for (int line = 0; line < 400; ++line) {
        source += "(value + call(\"text\", 1)) -- note\n";
    }

    auto gui = mountEditor({{"document", "main.lua"}, {"value", source}, {"minimap", true}, {"markers", core::Json::array({{{"line", 1}}, {{"line", 2}, {"kind", "error"}}})}});
    run(*gui, "focus");
    frames(30);
    ASSERT_EQ(countShapes(getColor(Theme::Color::BorderStrong), true), 2U);

    const test::AllocationTracker tracker;
    frames(10);
    EXPECT_EQ(tracker.getTotal(), 0U);
}

// The rules of a language highlight an edited line without allocating, so its edit allocates what the edit of a text without a language does.
// The first editor grows the lists that the editors of the app share, such as the texts that the platform may still edit, so the edits of two later ones compare.
TEST_F(CodeEditorTest, HighlightsAnEditedLineWithoutAllocating) {
    static_cast<void>(measureEdit("main.txt"));
    const std::size_t plain = measureEdit("main.txt");
    EXPECT_EQ(measureEdit("main.lua"), plain);
}

} // namespace haylen::ui
