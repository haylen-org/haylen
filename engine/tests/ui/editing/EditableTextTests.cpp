#include <gtest/gtest.h>

#include <memory>
#include <stdexcept>

#include "haylen/input/Key.hpp"
#include "haylen/math/Rect2D.hpp"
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

} // namespace haylen::ui
