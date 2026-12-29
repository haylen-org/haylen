#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/TextInput.hpp"
#include "haylen/ui/Gui.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

class EditableTextTest : public ::testing::Test, public test::UiFixture {
  protected:
    // The position of the caret and the top of the row that shows it.
    struct Caret {
        int position = 0;
        float top = 0.0F;
    };

    [[nodiscard]] Caret getCaret() {
        const auto& published = getFixture().device().getPlatformTextInput().getPublished();
        if (published.empty()) {
            throw std::runtime_error("The field published no state to the text input of the platform.");
        }

        return {published.back().selectionEnd, published.back().caret.y};
    }

    [[nodiscard]] Caret press(input::Key code) {
        key(code);
        return getCaret();
    }

    // What the native field sends for a key that it leaves to the UI, and for a letter that it typed on a revision.
    void move(platform::TextInput::Action action) {
        getEngine().handleEvent({.type = platform::Event::Type::TextAction, .textEdit = {.field = getField().id}, .textAction = action});
    }

    void typeNatively(std::uint64_t revision, std::string text, int caret) {
        getEngine().handleEvent({.type = platform::Event::Type::TextEdited, .textEdit = {.field = getField().id, .revision = revision, .text = std::move(text), .selectionStart = caret, .selectionEnd = caret}});
    }

    // What an input method composes from the start of the text on, which the native field reports on the revision it has.
    void composeNatively(std::string text) {
        const int end = static_cast<int>(text.size());
        getEngine().handleEvent({.type = platform::Event::Type::TextEdited, .textEdit = {.field = getField().id, .revision = getField().revision, .text = std::move(text), .selectionStart = end, .selectionEnd = end, .compositionStart = 0, .compositionEnd = end}});
        frames(1);
    }

    // What the native field reports on the revision it has, with the composition from a character to the caret where one runs.
    void report(std::string text, int caret, int composedFrom) {
        getEngine().handleEvent({.type = platform::Event::Type::TextEdited, .textEdit = {.field = getField().id, .revision = getField().revision, .text = std::move(text), .selectionStart = caret, .selectionEnd = caret, .compositionStart = composedFrom, .compositionEnd = composedFrom < 0 ? -1 : caret}});
    }

    [[nodiscard]] const platform::TextInput::Field& getField() {
        return getFixture().device().getPlatformTextInput().getPublished().back();
    }
};

// The place of a wrap ends one row and starts the next. End and a press past the end of a row stay on the row, the arrows step into the next row and back out of it, and a second End or Home goes on to the end of the whole line.
TEST_F(EditableTextTest, KeepsTheCaretOnItsSideOfAWrap) {
    constexpr int kLength = 87;
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "textArea", "id": "notes", "width": 400, "rows": 6, "value": "The tide rose over the harbor wall and the boats drifted toward the lighthouse at dusk."}]})");
    const math::Rect2D bounds = getBounds(*gui, "notes");
    click({bounds.x + 14.0F, bounds.y + 20.0F});
    const Caret start = press(input::Key::Home);
    ASSERT_EQ(start.position, 0);

    const Caret wrap = press(input::Key::End);
    EXPECT_GT(wrap.position, 0);
    ASSERT_LT(wrap.position, kLength);
    EXPECT_FLOAT_EQ(wrap.top, start.top);

    const Caret entered = press(input::Key::Right);
    EXPECT_EQ(entered.position, wrap.position);
    EXPECT_GT(entered.top, start.top);
    const Caret left = press(input::Key::Left);
    EXPECT_EQ(left.position, wrap.position - 1);
    EXPECT_FLOAT_EQ(left.top, start.top);

    click({bounds.getRight() - 4.0F, bounds.y + 20.0F});
    EXPECT_EQ(getCaret().position, wrap.position);
    EXPECT_FLOAT_EQ(getCaret().top, start.top);
    EXPECT_FLOAT_EQ(press(input::Key::Down).top, entered.top);

    // The second row is the shorter one, so the caret came down to its end and steps back into it before End brings it there again.
    EXPECT_FLOAT_EQ(press(input::Key::Left).top, entered.top);
    const Caret row = press(input::Key::End);
    EXPECT_FLOAT_EQ(row.top, entered.top);
    EXPECT_LT(row.position, kLength);
    EXPECT_EQ(press(input::Key::End).position, kLength);

    EXPECT_GE(press(input::Key::Home).position, row.position);
    EXPECT_EQ(press(input::Key::Home).position, 0);
}

// The down and up arrows keep the place of the caret across the lines, so a short line between two long ones does not move it to the start.
TEST_F(EditableTextTest, ComesBackToItsPlacePastAShortLine) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "textArea", "id": "notes", "width": 400, "rows": 6, "value": "Harbor lights\n\nHarbor lights"}]})");
    const math::Rect2D bounds = getBounds(*gui, "notes");
    click({bounds.getRight() - 4.0F, bounds.y + 20.0F});
    ASSERT_EQ(getCaret().position, 13);
    EXPECT_EQ(press(input::Key::Down).position, 14);
    EXPECT_EQ(press(input::Key::Down).position, 28);
    EXPECT_EQ(press(input::Key::Up).position, 14);
    EXPECT_EQ(press(input::Key::Up).position, 13);
}

// The native field wraps its hidden text at other places than the rows on screen, so the UI moves the caret between the rows, and the letters that the native field typed before it heard of the move land where the caret went, in their order.
TEST_F(EditableTextTest, MovesTheCaretOfTheNativeFieldBetweenTheRowsOnScreen) {
    using Action = platform::TextInput::Action;
    getFixture().device().setNativeTextInput(true);
    const std::string text = "The tide rose over the harbor wall and the boats drifted toward the lighthouse at dusk.";
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "textArea", "id": "notes", "width": 400, "rows": 6, "value": ")" + text + R"("}]})");
    const math::Rect2D bounds = getBounds(*gui, "notes");
    click({bounds.x + 14.0F, bounds.y + 20.0F});
    ASSERT_TRUE(getField().options.rowMoves);

    move(Action::MoveRowEnd);
    frames(2);
    const int wrap = getField().selectionEnd;
    ASSERT_GT(wrap, 0);
    ASSERT_LT(wrap, static_cast<int>(text.size()));
    move(Action::MoveRowStart);
    frames(2);
    ASSERT_EQ(getField().selectionEnd, 0);

    const std::uint64_t revision = getField().revision;
    move(Action::MoveRowDown);
    typeNatively(revision, "x" + text, 1);
    frames(2);
    typeNatively(revision, "xy" + text, 2);
    frames(2);
    EXPECT_EQ(getField().text, std::string(text).insert(static_cast<std::size_t>(wrap), "xy"));
    EXPECT_EQ(getField().selectionEnd, wrap + 2);

    move(Action::ExtendRowUp);
    frames(2);
    EXPECT_LT(getField().selectionStart, wrap);
    EXPECT_EQ(getField().selectionEnd, wrap + 2);
    EXPECT_TRUE(getField().selectionBackward);
}

// The UI keeps the one history of a field, so the native field asks it for each undo and redo, in the order of the edits around them, and hears what there is to undo and redo, which the menus of the system offer.
TEST_F(EditableTextTest, UndoesAndRedoesForTheNativeField) {
    using Action = platform::TextInput::Action;
    getFixture().device().setNativeTextInput(true);
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "textField", "id": "name", "width": 400, "value": "Ada"}]})");
    click(getBounds(*gui, "name").getCenter());
    frames(2);
    EXPECT_FALSE(getField().options.canUndo);

    typeNatively(getField().revision, "Ada L", 5);
    frames(2);
    EXPECT_TRUE(getField().options.canUndo);
    EXPECT_FALSE(getField().options.canRedo);

    move(Action::Undo);
    frames(2);
    EXPECT_EQ(getField().text, "Ada");
    EXPECT_FALSE(getField().options.canUndo);
    EXPECT_TRUE(getField().options.canRedo);
    move(Action::Redo);
    frames(2);
    EXPECT_EQ(getField().text, "Ada L");

    // The keys of one frame count in their order, also in the frame that ends the editing.
    typeNatively(getField().revision, "Ada", 3);
    move(Action::Undo);
    move(Action::Submit);
    frames(2);
    EXPECT_EQ(getFixture().device().getPlatformTextInput().getVisibleFields().front().text, "Ada L");
}

// The edits of a composition are one step, however long it takes: an undo in the middle takes it back whole, one after it takes back the word that it left, and a composition that the person cancelled leaves nothing to undo.
TEST_F(EditableTextTest, NeverLeavesHalfOfACompositionInTheHistory) {
    using Action = platform::TextInput::Action;
    getFixture().device().setNativeTextInput(true);
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "textField", "id": "name", "width": 400}]})");
    click(getBounds(*gui, "name").getCenter());
    frames(2);

    composeNatively("k");
    frames(60);
    composeNatively("ka");
    move(Action::Undo);
    frames(2);
    EXPECT_EQ(getField().text, "");
    EXPECT_FALSE(getField().options.canUndo);

    composeNatively("k");
    frames(60);
    composeNatively("ka");
    typeNatively(getField().revision, "\u304B", 1);
    frames(2);
    move(Action::Undo);
    frames(2);
    EXPECT_EQ(getField().text, "");
    EXPECT_FALSE(getField().options.canUndo);

    composeNatively("k");
    typeNatively(getField().revision, "", 0);
    frames(2);
    EXPECT_FALSE(getField().options.canUndo);
}

// A text that the app gives the field while an input method composes ends the composition, so what comes after it takes steps as ever.
TEST_F(EditableTextTest, EndsTheCompositionThatATextOfTheAppReplaces) {
    using Action = platform::TextInput::Action;
    getFixture().device().setNativeTextInput(true);
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "textField", "id": "name", "width": 400}]})");
    click(getBounds(*gui, "name").getCenter());
    frames(2);
    composeNatively("k");
    gui->set("name", {{"value", "tide"}});
    frames(2);
    ASSERT_EQ(getField().text, "tide");

    typeNatively(getField().revision, "tides", 5);
    frames(60);
    typeNatively(getField().revision, "tides!", 6);
    frames(2);
    move(Action::Undo);
    frames(2);
    EXPECT_EQ(getField().text, "tides");
}

// The platforms report the letters of a word in different ways, each letter in a frame of its own, and every way leaves the one step that letters without a pause are: a letter that comes back unchanged once the field published itself, a caret that arrives after its letter, a letter that the keyboard composes and lets go, and a word that the keyboard corrects at once.
TEST_F(EditableTextTest, KeepsTheLettersOfAWordOneStepHoweverThePlatformReportsThem) {
    using Action = platform::TextInput::Action;
    struct Report {
        std::string_view text;
        int caret = 0;
        int composedFrom = -1;
    };
    struct Case {
        std::string_view description;
        std::vector<Report> reports;
    };
    // clang-format off
    const std::array cases = {
        Case{"letters that come once", {{"o", 1}, {"oi", 2}, {"oie", 3}}},
        Case{"letters that come back unchanged", {{"o", 1}, {"o", 1}, {"oi", 2}, {"oi", 2}, {"oie", 3}, {"oie", 3}}},
        Case{"letters whose caret comes later", {{"o", 0}, {"o", 1}, {"oi", 1}, {"oi", 2}, {"oie", 2}, {"oie", 3}}},
        Case{"letters that the keyboard composes one by one", {{"o", 1, 0}, {"o", 1}, {"oi", 2, 1}, {"oi", 2}, {"oie", 3, 2}, {"oie", 3}}},
        Case{"letters that the keyboard takes into a composition once they are there", {{"o", 1}, {"o", 1, 0}, {"oi", 2}, {"oi", 2, 0}, {"oie", 3}, {"oie", 3, 0}, {"oie", 3}}},
        Case{"a word that the keyboard composes letter after letter", {{"o", 1, 0}, {"oi", 2, 0}, {"oie", 3, 0}, {"oie ", 4}}},
        Case{"a word that the keyboard corrects", {{"t", 1}, {"te", 2}, {"teh", 3}, {"the ", 4}}},
    };
    // clang-format on

    getFixture().device().setNativeTextInput(true);
    for (const Case& entry : cases) {
        SCOPED_TRACE(entry.description);
        auto gui = mount(R"({"kind": "column", "children": [{"kind": "textField", "id": "name", "width": 400}]})");
        click(getBounds(*gui, "name").getCenter());
        frames(2);
        for (const Report& report : entry.reports) {
            this->report(std::string(report.text), report.caret, report.composedFrom);
            frames(1);
        }

        EXPECT_EQ(getField().text, entry.reports.back().text);
        move(Action::Undo);
        frames(2);
        EXPECT_EQ(getField().text, "");
        EXPECT_FALSE(getField().options.canUndo);
    }
}

// What the person typed into a password never comes back once the field let the editing go.
TEST_F(EditableTextTest, ForgetsTheHistoryOfASecretOnceItsEditingEnds) {
    getFixture().device().setNativeTextInput(true);
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "secretField", "id": "password", "width": 400}, {"kind": "textField", "id": "name", "width": 400}]})");
    click(getBounds(*gui, "password").getCenter());
    frames(2);
    typeNatively(getField().revision, "tide", 4);
    frames(2);
    ASSERT_TRUE(getField().options.canUndo);

    click(getBounds(*gui, "name").getCenter());
    frames(2);
    click(getBounds(*gui, "password").getCenter());
    frames(2);
    EXPECT_EQ(getField().text, "tide");
    EXPECT_FALSE(getField().options.canUndo);
}

} // namespace haylen::ui
