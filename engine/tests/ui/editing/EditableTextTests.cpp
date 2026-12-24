#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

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

    // What the native field sends for a key that moves by rows, and for a letter that it typed on a revision.
    void move(platform::TextInput::Action action) {
        getEngine().handleEvent({.type = platform::Event::Type::TextAction, .textEdit = {.field = getField().id}, .textAction = action});
    }

    void typeNatively(std::uint64_t revision, std::string text, int caret) {
        getEngine().handleEvent({.type = platform::Event::Type::TextEdited, .textEdit = {.field = getField().id, .revision = revision, .text = std::move(text), .selectionStart = caret, .selectionEnd = caret}});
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

} // namespace haylen::ui
