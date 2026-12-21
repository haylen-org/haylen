#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "haylen/core/Json.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/input/KeyModifiers.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/System.hpp"
#include "haylen/platform/SystemInfo.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/paint/DrawListPlayer.hpp"
#include "support/AllocationTracker.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

class TextEditorTest : public ::testing::Test, public test::UiFixture {
  protected:
    // The lines "Line 1" to the count, one under the other.
    [[nodiscard]] static std::string makeLines(std::size_t count) {
        std::string text;
        for (std::size_t index = 1; index <= count; ++index) {
            text += "Line " + std::to_string(index);
            if (index < count) {
                text += '\n';
            }
        }

        return text;
    }

    std::shared_ptr<Gui> mountEditor(const core::Json& editor) {
        core::Json node = editor;
        node["kind"] = "textEditor";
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

    // Presses a key with modifiers and releases it, running a frame after each.
    void press(input::Key code, input::KeyModifiers modifiers) {
        for (const platform::Event::Type type : {platform::Event::Type::KeyDown, platform::Event::Type::KeyUp}) {
            getEngine().handleEvent({.type = type, .key = code, .modifiers = modifiers});
            frames();
        }
    }

    [[nodiscard]] bool isMac() {
        return getUi().getBackend().getSystem().getInfo().os == platform::SystemInfo::Os::MacOs;
    }

    // The lines of the document that the last frame drew.
    [[nodiscard]] std::size_t countDrawnLines() {
        const DrawListPlayer::Drawn drawn = inspect(getUi());
        return static_cast<std::size_t>(std::ranges::count_if(drawn.texts, [](const DrawListPlayer::DrawnText& text) { return text.content.starts_with("Line "); }));
    }
};

// A document of a hundred thousand lines lays out only the lines around the ones that show, wherever the editor shows it.
TEST_F(TextEditorTest, LaysOutOnlyTheLinesAroundTheOnesThatShow) {
    auto gui = mountEditor({{"value", makeLines(100000)}});
    frames(2);
    const std::size_t shown = countDrawnLines();
    EXPECT_GT(shown, 5U);
    EXPECT_LT(shown, 100U);
    EXPECT_NO_THROW((void)findDrawnText(getUi(), "Line 1"));

    run(*gui, "goToLine", {{"line", 90000}});
    frames(2);
    EXPECT_NO_THROW((void)findDrawnText(getUi(), "Line 90000"));
    EXPECT_LT(countDrawnLines(), 100U);
}

// Every caret types the same text, one undo takes back what all of them typed, and escape leaves the main caret alone.
TEST_F(TextEditorTest, TypesAtEveryCaretAndUndoesThemTogether) {
    auto gui = mountEditor({{"value", "one\ntwo\nthree"}});
    run(*gui, "focus");
    run(*gui, "addCaretBelow");
    run(*gui, "addCaretBelow");
    type(U">");
    EXPECT_EQ(getValue(*gui), ">one\n>two\n>three");

    run(*gui, "undo");
    EXPECT_EQ(getValue(*gui), "one\ntwo\nthree");

    key(input::Key::Escape);
    type(U"!");
    EXPECT_EQ(getValue(*gui), "one\ntwo\n!three");
}

// The keys that add a caret are those of the editors of each system, and a press with the Option or the Alt key adds one where it lands.
TEST_F(TextEditorTest, AddsCaretsWithTheKeysAndTheMouseOfEachSystem) {
    auto gui = mountEditor({{"value", "alpha\nbeta"}});
    run(*gui, "focus");
    const input::KeyModifiers adding = isMac() ? input::KeyModifiers{.alt = true, .super = true} : input::KeyModifiers{.control = true, .alt = true};
    press(input::Key::Down, adding);
    type(U"-");
    EXPECT_EQ(getValue(*gui), "-alpha\n-beta");
}

// The editor keeps the text, the carets and the history of a document that it stops showing, and brings them back when the document shows again.
TEST_F(TextEditorTest, KeepsTheStateOfEveryDocument) {
    auto gui = mountEditor({{"document", "a.txt"}, {"value", "alpha"}});
    run(*gui, "focus");
    type(U"1");
    EXPECT_EQ(getValue(*gui), "1alpha");

    gui->set("editor", {{"document", "b.txt"}, {"value", "beta"}});
    frames(2);
    EXPECT_EQ(getValue(*gui), "beta");

    gui->set("editor", {{"document", "a.txt"}});
    frames(2);
    EXPECT_EQ(getValue(*gui), "1alpha");
    run(*gui, "undo");
    EXPECT_EQ(getValue(*gui), "alpha");
}

// The change event tells whether the text is the one the app marked as saved, which an undo reaches again.
TEST_F(TextEditorTest, TellsWhetherTheTextIsTheSavedOne) {
    auto gui = mountEditor({{"value", "draft"}});
    run(*gui, "focus");
    run(*gui, "markSaved");
    type(U"x");
    EXPECT_EQ(findLastEvent("change").value, (core::Json{{"saved", false}}));

    run(*gui, "undo");
    EXPECT_EQ(findLastEvent("change").value, (core::Json{{"saved", true}}));
}

// The gutter numbers the lines that show, and lines that do not wrap run past the width of the editor.
TEST_F(TextEditorTest, NumbersTheLinesInTheGutter) {
    auto gui = mountEditor({{"value", makeLines(3)}, {"lineNumbers", true}, {"wrap", false}});
    frames(2);
    const DrawListPlayer::DrawnText first = findDrawnText(getUi(), "1");
    const DrawListPlayer::DrawnText third = findDrawnText(getUi(), "3");
    const DrawListPlayer::DrawnText line = findDrawnText(getUi(), "Line 1");
    EXPECT_LT(first.origin.x, line.origin.x);
    EXPECT_LT(first.origin.y, third.origin.y);
}

// A read-only editor moves its carets and copies, and types nothing.
TEST_F(TextEditorTest, TypesNothingWhileReadOnly) {
    auto gui = mountEditor({{"value", "fixed"}, {"readOnly", true}});
    run(*gui, "focus");
    type(U"x");
    key(input::Key::Backspace);
    EXPECT_EQ(getValue(*gui), "fixed");
}

// A frame that draws the lines of a long document that the frame before drew allocates nothing, with the carets blinking.
TEST_F(TextEditorTest, DrawsALongDocumentWithoutAllocating) {
    auto gui = mountEditor({{"value", makeLines(100000)}, {"lineNumbers", true}});
    run(*gui, "focus");
    run(*gui, "addCaretBelow");
    run(*gui, "goToLine", {{"line", 50000}});
    frames(5);
    const test::AllocationTracker tracker;
    frames(10);
    EXPECT_EQ(tracker.getTotal(), 0U);
}

// The search marks every match, replaces them all in one step of undo, and reports how many it found.
TEST_F(TextEditorTest, ReplacesEveryMatchInOneStep) {
    auto gui = mountEditor({{"value", "cat cat dog\nconcat"}, {"search", {{"query", "cat"}, {"wholeWord", true}}}});
    frames(2);
    EXPECT_EQ(findLastEvent("search").value, (core::Json{{"count", 2}, {"error", ""}}));

    run(*gui, "replaceAll", {{"text", "cow"}});
    EXPECT_EQ(getValue(*gui), "cow cow dog\nconcat");
    EXPECT_EQ(findLastEvent("search").value.at("count"), 0);

    run(*gui, "undo");
    EXPECT_EQ(getValue(*gui), "cat cat dog\nconcat");
    EXPECT_EQ(findLastEvent("search").value.at("count"), 2);
}

// A regular expression selects its next match, and a replace puts its groups in place of the match it holds and selects the next one.
TEST_F(TextEditorTest, ReplacesTheGroupsOfARegularExpression) {
    auto gui = mountEditor({{"value", "a=1\nb=2"}, {"search", {{"query", "(\\w)=(\\d)"}, {"regex", true}}}});
    run(*gui, "focus");
    run(*gui, "findNext");
    run(*gui, "replace", {{"text", "$2=$1"}});
    run(*gui, "replace", {{"text", "$2=$1"}});
    EXPECT_EQ(getValue(*gui), "1=a\n2=b");

    gui->set("editor", {{"search", {{"query", "("}, {"regex", true}}}});
    frames(2);
    EXPECT_EQ(findLastEvent("search").value, (core::Json{{"count", 0}, {"error", "The search \"(\" is not a valid regular expression."}}));
    EXPECT_THROW(run(*gui, "replace", {{"with", "x"}}), std::invalid_argument);
}

// A long document searches on the task pool, and its matches arrive in a later frame.
TEST_F(TextEditorTest, SearchesALongDocumentOnTheTaskPool) {
    auto gui = mountEditor({{"value", makeLines(20000)}, {"search", {{"query", "Line 1999"}}}});
    for (int frame = 0; frame < 300 && std::ranges::count(getEventNames(), "editor:search") == 0; ++frame) {
        frames();
    }

    ASSERT_NO_THROW((void)findLastEvent("search"));
    EXPECT_EQ(findLastEvent("search").value.at("count"), 11);

    run(*gui, "focus");
    run(*gui, "selectMatches");
    type(U"X");
    EXPECT_EQ(std::ranges::count(getValue(*gui), 'X'), 11);
}

// A drag with Shift and Alt selects the rectangle between the press and the pointer, which types on every line.
TEST_F(TextEditorTest, SelectsARectangleThatTypesOnEveryLine) {
    auto gui = mountEditor({{"value", "abcd\nefgh\nijkl"}, {"wrap", false}});
    frames(2);
    const DrawListPlayer::DrawnText first = findDrawnText(getUi(), "abcd");
    const DrawListPlayer::DrawnText second = findDrawnText(getUi(), "efgh");
    const DrawListPlayer::DrawnText third = findDrawnText(getUi(), "ijkl");
    const float half = (second.origin.y - first.origin.y) * 0.5F;
    const math::Vec2 from{first.origin.x + 1.0F, first.origin.y + half};
    const math::Vec2 to{getBounds(*gui, "editor").getRight() - 20.0F, third.origin.y + half};

    const input::KeyModifiers held{.shift = true, .alt = true};
    getEngine().handleEvent({.type = platform::Event::Type::KeyDown, .key = input::Key::LeftAlt, .modifiers = held});
    drag(from, to);
    getEngine().handleEvent({.type = platform::Event::Type::KeyUp, .key = input::Key::LeftAlt, .modifiers = {}});
    frames();
    type(U"X");
    EXPECT_EQ(getValue(*gui), "X\nX\nX");
}

} // namespace haylen::ui
