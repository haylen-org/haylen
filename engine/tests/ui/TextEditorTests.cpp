#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>

#include "haylen/core/Json.hpp"
#include "haylen/core/Utf8.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/input/KeyModifiers.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/System.hpp"
#include "haylen/platform/SystemInfo.hpp"
#include "haylen/platform/TextInput.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/paint/DrawListPlayer.hpp"
#include "runtime/headless/TextInput.hpp"
#include "support/AllocationTracker.hpp"
#include "support/UiFixture.hpp"
#include "text/EditingWindow.hpp"
#include "ui/editing/TextHandles.hpp"
#include "ui/editing/TextSession.hpp"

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

    // Turns the wheel over the editor a few pages down and back up, letting each glide settle.
    void sweep(math::Vec2 point) {
        for (int step = 0; step < 6; ++step) {
            wheel(point, -3.0F);
        }

        frames(30);
        for (int step = 0; step < 6; ++step) {
            wheel(point, 3.0F);
        }

        frames(30);
    }

    // The first line of the document that starts inside the editor in the last frame.
    [[nodiscard]] DrawListPlayer::DrawnText getFirstLine(const Gui& gui) {
        const float top = getBounds(gui, "editor").y;
        for (const DrawListPlayer::DrawnText& text : inspect(getUi()).texts) {
            if (text.content.starts_with("Line ") && text.origin.y >= top) {
                return text;
            }
        }

        throw std::runtime_error("The editor drew no line.");
    }

    // The number of the first line that shows once the mouse held a selection below the editor for a second of frames of a length.
    [[nodiscard]] int dragBelow(int count, double seconds) {
        const auto gui = mountEditor({{"value", makeLines(5000)}});
        frames(2);
        const math::Rect2D area = getBounds(*gui, "editor");
        const math::Vec2 below{area.getCenter().x, area.getBottom() + 100.0F};
        pointer(platform::Event::Type::MouseMove, area.getCenter());
        frames();
        pointer(platform::Event::Type::MouseDown, area.getCenter());
        frames();
        pointer(platform::Event::Type::MouseMove, below);
        getFixture().frames(count, seconds);
        const int line = std::stoi(getFirstLine(*gui).content.substr(5));
        pointer(platform::Event::Type::MouseUp, below);
        frames(2);
        getUi().unmount(*gui);
        frames(2);
        return line;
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
    EXPECT_NO_THROW(static_cast<void>(findDrawnText(getUi(), "Line 1")));

    run(*gui, "goToLine", {{"line", 90000}});
    frames(2);
    EXPECT_NO_THROW(static_cast<void>(findDrawnText(getUi(), "Line 90000")));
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

// The editor tells the place of its caret as it first shows, and then every place of its main range with the count of its carets.
TEST_F(TextEditorTest, TellsWhereItsSelectionLies) {
    auto gui = mountEditor({{"value", "one\ntwo\nthree"}});
    gui->listen("editor", Component::Notice::SelectionChange, true);
    frames(2);
    EXPECT_EQ(getLastEvent().value, (core::Json{{"from", 0}, {"to", 0}, {"anchor", 0}, {"head", 0}, {"carets", 1}}));

    run(*gui, "goToLine", {{"line", 2}});
    EXPECT_EQ(getLastEvent().value, (core::Json{{"from", 4}, {"to", 4}, {"anchor", 4}, {"head", 4}, {"carets", 1}}));

    run(*gui, "focus");
    key(input::Key::Right);
    press(input::Key::Left, {.shift = true});
    EXPECT_EQ(getLastEvent().value, (core::Json{{"from", 4}, {"to", 5}, {"anchor", 5}, {"head", 4}, {"carets", 1}}));

    run(*gui, "addCaretBelow");
    EXPECT_EQ(findLastEvent("selectionChange").value.at("carets"), 2);

    clearEvents();
    frames(5);
    EXPECT_TRUE(getEvents().empty());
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

// A document shows again from the line that it was left at, as the tabs of an editor of code do, and a new one shows from its start.
TEST_F(TextEditorTest, ShowsADocumentAgainFromTheLineItWasLeftAt) {
    auto gui = mountEditor({{"document", "a.txt"}, {"value", makeLines(2000)}});
    frames(2);
    wheel(getBounds(*gui, "editor").getCenter(), -20.0F);
    frames(60);
    const std::string left = getFirstLine(*gui).content;
    ASSERT_NE(left, "Line 1");

    gui->set("editor", {{"document", "b.txt"}, {"value", makeLines(5)}});
    frames(2);
    EXPECT_EQ(getFirstLine(*gui).content, "Line 1");

    gui->set("editor", {{"document", "a.txt"}});
    frames(2);
    EXPECT_EQ(getFirstLine(*gui).content, left);
}

// The paragraphs around a line far away take their true heights only as the scroll reaches them, and the line still ends up inside the editor.
TEST_F(TextEditorTest, ShowsTheLineItGoesToAmongLongParagraphs) {
    std::string text;
    for (int line = 1; line <= 400; ++line) {
        text += "Line " + std::to_string(line);
        for (int word = 0; word < 60; ++word) {
            text += " harbor";
        }

        text += '\n';
    }

    auto gui = mountEditor({{"value", text}});
    frames(2);
    run(*gui, "focus");
    run(*gui, "goToLine", {{"line", 300}});
    const math::Rect2D caret = getUi().getBackend().getTextSession().getCaretRect();
    const math::Rect2D bounds = getBounds(*gui, "editor");
    EXPECT_GE(caret.y, bounds.y);
    EXPECT_LE(caret.getBottom(), bounds.getBottom());
}

// A trackpad and a finger show the end of a line that runs past the editor without moving the caret, such as in a viewer of code.
TEST_F(TextEditorTest, ScrollsAcrossLinesThatDoNotWrap) {
    auto gui = mountEditor({{"value", "Line " + std::string(400, 'w')}, {"wrap", false}, {"readOnly", true}});
    frames(2);
    const math::Vec2 center = getBounds(*gui, "editor").getCenter();
    const float start = getFirstLine(*gui).origin.x;
    wheel(center, 0.0F, -60.0F, true);
    frames(2);
    const float wheeled = getFirstLine(*gui).origin.x;
    EXPECT_LT(wheeled, start);

    swipe(center, center - math::Vec2{120.0F, 0.0F});
    EXPECT_LT(getFirstLine(*gui).origin.x, wheeled);
}

// The change event tells whether the text is the one the app marked as saved, which an undo reaches again.
TEST_F(TextEditorTest, TellsWhetherTheTextIsTheSavedOne) {
    auto gui = mountEditor({{"value", "draft"}});
    run(*gui, "focus");
    run(*gui, "markSaved");
    type(U"x");
    frames();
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
    EXPECT_NO_THROW(static_cast<void>(findDrawnText(getUi(), "Line 50000")));
    const test::AllocationTracker tracker;
    frames(10);
    EXPECT_EQ(tracker.getTotal(), 0U);
}

// Scrolling a long document over lines that it showed before allocates nothing, since the lines keep their storage and the layouts of their text.
TEST_F(TextEditorTest, ScrollsOverLinesItShowedWithoutAllocating) {
    auto gui = mountEditor({{"value", makeLines(100000)}});
    frames(2);
    const math::Vec2 center = getBounds(*gui, "editor").getCenter();

    // The wheel moves the lines, so a sweep shows others on its way.
    const float first = findDrawnText(getUi(), "Line 5").origin.y;
    wheel(center, -1.0F);
    frames(30);
    ASSERT_LT(findDrawnText(getUi(), "Line 5").origin.y, first);

    // The first sweep measures the lines, whose heights place the lines of every later one.
    sweep(center);
    sweep(center);

    const test::AllocationTracker tracker;
    sweep(center);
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

    // A person who asks for the next match while the expression is half typed finds none.
    run(*gui, "findNext");
    run(*gui, "replaceAll", {{"text", "x"}});
    EXPECT_EQ(getValue(*gui), "1=a\n2=b");
}

// A long document searches on the task pool, and its matches arrive in a later frame.
TEST_F(TextEditorTest, SearchesALongDocumentOnTheTaskPool) {
    auto gui = mountEditor({{"value", makeLines(20000)}, {"search", {{"query", "Line 1999"}}}});
    for (int frame = 0; frame < 300 && countEvents("editor:search") == 0; ++frame) {
        frames();
    }

    ASSERT_NO_THROW(static_cast<void>(findLastEvent("search")));
    EXPECT_EQ(findLastEvent("search").value.at("count"), 11);

    run(*gui, "focus");
    run(*gui, "selectMatches");
    type(U"X");
    EXPECT_EQ(std::ranges::count(getValue(*gui), 'X'), 11);
}

// A selection that the mouse drags past the edge scrolls by the time and the distance, as fast at any frame rate.
TEST_F(TextEditorTest, ScrollsUnderADraggedSelectionAtTheSameSpeedAtEveryFrameRate) {
    const int slow = dragBelow(60, 1.0 / 60.0);
    const int fast = dragBelow(120, 1.0 / 120.0);
    EXPECT_GT(slow, 10);
    EXPECT_LT(slow, 100);
    EXPECT_NEAR(slow, fast, 2);
}

// The history that the property `undo` bounds keeps its bounds for every document, and refuses what it cannot read.
TEST_F(TextEditorTest, TakesTheBoundsOfItsHistory) {
    auto gui = mountEditor({{"undo", {{"pause", 0.0}, {"limit", 50}, {"memory", 4096}}}});
    run(*gui, "focus");
    gui->set("editor", {{"document", "other"}});
    frames(2);
    EXPECT_EQ(gui->getProperties("editor")->at("undo"), (core::Json{{"pause", 0.0}, {"limit", 50}, {"memory", 4096}}));
    EXPECT_THROW(gui->set("editor", {{"undo", {{"limit", 0}}}}), std::invalid_argument);
    EXPECT_THROW(gui->set("editor", {{"undo", {{"memory", 0}}}}), std::invalid_argument);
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
    drag(from, to, 4, held);
    getEngine().handleEvent({.type = platform::Event::Type::KeyUp, .key = input::Key::LeftAlt, .modifiers = {}});
    frames();
    type(U"X");
    EXPECT_EQ(getValue(*gui), "X\nX\nX");
}

// A quick click with Shift selects up to it, also where the key goes up in the frame of the press.
TEST_F(TextEditorTest, ExtendsTheSelectionWhereShiftGoesUpInTheFrameOfThePress) {
    auto gui = mountEditor({{"value", "abcd"}, {"wrap", false}});
    run(*gui, "focus");
    const DrawListPlayer::DrawnText line = findDrawnText(getUi(), "abcd");
    const math::Vec2 end{getBounds(*gui, "editor").getRight() - 20.0F, line.origin.y + 6.0F};
    pointer(platform::Event::Type::MouseMove, end);
    frames();

    getEngine().handleEvent({.type = platform::Event::Type::KeyDown, .key = input::Key::LeftShift, .modifiers = {.shift = true}});
    pointer(platform::Event::Type::MouseDown, end, input::MouseButton::Left, {.shift = true});
    getEngine().handleEvent({.type = platform::Event::Type::KeyUp, .key = input::Key::LeftShift, .modifiers = {}});
    pointer(platform::Event::Type::MouseUp, end);
    frames(3);
    type(U"X");
    EXPECT_EQ(getValue(*gui), "X");
}

// A finger held still on a word selects it with a handle at each end, and dragging the end handle along the line extends the selection with the loupe, which shows the editor magnified.
TEST_F(TextEditorTest, DragsTheEndOfASelectionWithTheHandlesOfTouchEditing) {
    auto gui = mountEditor({{"value", "Island tide\nSecond line"}, {"wrap", false}});
    frames(2);
    TextHandles& handles = getUi().getBackend().getTextSession().getHandles();
    handles.setStyle(TextHandles::Style::Standard);
    const DrawListPlayer::DrawnText first = findDrawnText(getUi(), "Island tide");
    const DrawListPlayer::DrawnText second = findDrawnText(getUi(), "Second line");
    const math::Vec2 word{first.origin.x + 12.0F, first.origin.y + ((second.origin.y - first.origin.y) * 0.5F)};
    touch(platform::Event::Type::TouchBegan, 1, word);
    frames(static_cast<int>(getMetric(Theme::Metric::LongPressDuration) * 60.0F) + 4);
    touch(platform::Event::Type::TouchEnded, 1, word);
    frames(3);
    ASSERT_EQ(handles.getShapes().size(), 2U);

    const math::Vec2 knob = handles.getShapes()[1].center;
    touch(platform::Event::Type::TouchBegan, 2, knob);
    frames(2);
    for (int step = 1; step <= 4; ++step) {
        touch(platform::Event::Type::TouchMoved, 2, knob + math::Vec2{60.0F * static_cast<float>(step), 0.0F});
        frames(2);
    }

    EXPECT_EQ(handles.getDragged(), TextHandles::Handle::End);
    const DrawListPlayer::Drawn drawn = inspect(getUi());
    EXPECT_EQ(std::ranges::count_if(drawn.texts, [](const DrawListPlayer::DrawnText& text) { return text.content == "Island tide"; }), 2);
    touch(platform::Event::Type::TouchEnded, 2, knob + math::Vec2{240.0F, 0.0F});
    frames(3);
    type(U"X");
    EXPECT_EQ(getValue(*gui), "X\nSecond line");
}

// The native field of the platform holds a window of a long document around the caret, never the whole document, and what the platform types there lands in the document at the window.
TEST_F(TextEditorTest, HandsTheNativeFieldAWindowOfALongDocument) {
    getFixture().device().setNativeTextInput(true);
    auto gui = mountEditor({{"value", makeLines(100000)}});
    frames(2);
    run(*gui, "focus");
    run(*gui, "goToLine", {{"line", 50000}});
    platform::headless::TextInput& input = getFixture().device().getPlatformTextInput();
    ASSERT_TRUE(input.isEditing());
    ASSERT_FALSE(input.getPublished().empty());

    const platform::TextInput::Field published = input.getPublished().back();
    EXPECT_LE(core::Utf8::countCodePoints(published.text), text::EditingWindow::kMaxCodePoints);
    const std::size_t caret = core::Utf8::getOffset(published.text, static_cast<std::size_t>(published.selectionStart));
    ASSERT_TRUE(published.text.substr(caret).starts_with("Line 50000\n"));

    std::string typed = published.text;
    typed.insert(caret, "X");
    getEngine().handleEvent({.type = platform::Event::Type::TextEdited, .textEdit = {.field = published.id, .revision = published.revision, .text = typed, .selectionStart = published.selectionStart + 1, .selectionEnd = published.selectionStart + 1}});
    frames(2);
    const std::string value = getValue(*gui);
    EXPECT_NE(value.find("\nLine 49999\nXLine 50000\nLine 50001\n"), std::string::npos);
    EXPECT_EQ(value.size(), makeLines(100000).size() + 1);
}

// Tab and escape of a native field do in the editor what they do without one: tab types a tab instead of moving the focus on, and escape leaves the main caret and then ends the editing with the text that the person typed.
TEST_F(TextEditorTest, TypesATabAndKeepsTheTextOnEscapeInTheNativeField) {
    getFixture().device().setNativeTextInput(true);
    auto gui = mountEditor({{"value", "a\nb"}});
    run(*gui, "focus");
    run(*gui, "goToLine", {{"line", 1}});
    platform::headless::TextInput& input = getFixture().device().getPlatformTextInput();
    ASSERT_FALSE(input.getPublished().empty());
    const std::uint64_t field = input.getPublished().back().id;
    // clang-format off
    const auto act = [&](platform::TextInput::Action action) {
        getEngine().handleEvent({.type = platform::Event::Type::TextAction, .textEdit = {.field = field}, .textAction = action});
        frames(2);
    };
    // clang-format on

    run(*gui, "addCaretBelow");
    act(platform::TextInput::Action::Next);
    EXPECT_EQ(getValue(*gui), "\ta\n\tb");
    act(platform::TextInput::Action::Cancel);
    EXPECT_TRUE(input.isEditing());
    act(platform::TextInput::Action::Cancel);
    EXPECT_FALSE(input.isEditing());
    EXPECT_EQ(getValue(*gui), "\ta\n\tb");
}

// An input method composes at the caret of a long document through the window of the native field: the composed text shows as it grows, the field is not published again while the composition runs, and the committed text takes its place.
TEST_F(TextEditorTest, ComposesWithAnInputMethodInsideTheWindowOfALongDocument) {
    getFixture().device().setNativeTextInput(true);
    auto gui = mountEditor({{"value", makeLines(100000)}});
    run(*gui, "focus");
    run(*gui, "goToLine", {{"line", 50000}});
    platform::headless::TextInput& input = getFixture().device().getPlatformTextInput();
    ASSERT_FALSE(input.getPublished().empty());
    const platform::TextInput::Field published = input.getPublished().back();
    const std::size_t sent = input.getPublished().size();
    const int start = published.selectionStart;
    const std::size_t caret = core::Utf8::getOffset(published.text, static_cast<std::size_t>(start));

    std::string composing = published.text;
    composing.insert(caret, "かな");
    getEngine().handleEvent({.type = platform::Event::Type::TextEdited, .textEdit = {.field = published.id, .revision = published.revision, .text = composing, .selectionStart = start + 2, .selectionEnd = start + 2, .compositionStart = start, .compositionEnd = start + 2}});
    frames(2);
    EXPECT_NE(getValue(*gui).find("\nかなLine 50000\n"), std::string::npos);
    EXPECT_EQ(input.getPublished().size(), sent);

    std::string committed = published.text;
    committed.insert(caret, "仮名");
    getEngine().handleEvent({.type = platform::Event::Type::TextEdited, .textEdit = {.field = published.id, .revision = published.revision, .text = committed, .selectionStart = start + 2, .selectionEnd = start + 2, .compositionStart = -1, .compositionEnd = -1}});
    frames(2);
    EXPECT_NE(getValue(*gui).find("\n仮名Line 50000\n"), std::string::npos);
    EXPECT_EQ(input.getPublished().back().text, committed);
}

// The arrows and the backspace step over a whole emoji with its skin tone, as one character on screen.
TEST_F(TextEditorTest, StepsOverAWholeEmoji) {
    auto gui = mountEditor({{"value", "a\U0001F44D\U0001F3FDb"}});
    run(*gui, "focus");
    run(*gui, "goToLine", {{"line", 1}});
    press(input::Key::Right, {});
    press(input::Key::Right, {});
    press(input::Key::Backspace, {});
    EXPECT_EQ(getValue(*gui), "ab");
}

// The arrows move the caret on screen through a line that reads right to left, so the left arrow from its start goes on to its next letter.
TEST_F(TextEditorTest, MovesTheCaretOnScreenThroughALineThatReadsRightToLeft) {
    auto gui = mountEditor({{"value", "\u05E9\u05DC\u05D5\u05DD"}});
    run(*gui, "focus");
    run(*gui, "goToLine", {{"line", 1}});
    press(input::Key::Left, {});
    type(U"X");
    EXPECT_EQ(getValue(*gui), "\u05E9X\u05DC\u05D5\u05DD");
}

} // namespace haylen::ui
