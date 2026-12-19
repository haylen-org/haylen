#include <gtest/gtest.h>

#include <string>

#include "haylen/text/Document.hpp"
#include "ui/editing/TextWindow.hpp"

namespace haylen::ui {

// Finds the part of a document that crosses to the native text input, and maps the edits of the platform back.
class TextWindowTest : public ::testing::Test {
  protected:
    [[nodiscard]] static std::string repeat(std::string_view piece, std::size_t count) {
        std::string text;
        for (std::size_t index = 0; index < count; ++index) {
            text += piece;
        }

        return text;
    }
};

// A short document crosses whole, and a long one crosses as the whole paragraphs around the selection that fit the bound.
TEST_F(TextWindowTest, TakesTheParagraphsAroundTheSelection) {
    const text::Document shortText("one\ntwo");
    EXPECT_EQ(TextWindow::find(shortText, 1, 1, 16), TextWindow(0, 7));

    const text::Document lines("aaaa\nbbbb\ncccc\ndddd\neeee");
    const TextWindow window = TextWindow::find(lines, 11, 12, 14);
    EXPECT_EQ(window, TextWindow(5, 19));
    EXPECT_EQ(lines.getText(window.getBegin(), window.getEnd()), "bbbb\ncccc\ndddd");
}

// A paragraph longer than the bound keeps the selection with text on both sides, cut at the starts of characters.
TEST_F(TextWindowTest, CutsAParagraphLongerThanTheBound) {
    const std::string line = repeat("é", 100);
    const text::Document document(line);
    const TextWindow window = TextWindow::find(document, 100, 102, 11);
    EXPECT_EQ(window, TextWindow(90, 112));
    EXPECT_TRUE(document.isBoundary(window.getBegin()));
    EXPECT_TRUE(document.isBoundary(window.getEnd()));
}

// The platform reports the whole window, and the change keeps what both share, never splitting a character whose bytes start alike.
TEST_F(TextWindowTest, MapsAnEditOfThePlatformToOneChange) {
    const text::Document document("first\ncafé au lait\nlast");
    const TextWindow window(6, 19);
    const text::ChangeSet::Change typed = window.diff(document, "café au laits");
    EXPECT_EQ(typed, (text::ChangeSet::Change{.from = 19, .to = 19, .text = "s"}));

    const text::ChangeSet::Change accent = window.diff(document, "cafè au lait");
    EXPECT_EQ(accent, (text::ChangeSet::Change{.from = 9, .to = 11, .text = "è"}));

    const text::ChangeSet::Change removed = window.diff(document, "café lait");
    EXPECT_EQ(removed, (text::ChangeSet::Change{.from = 12, .to = 15, .text = ""}));
}

} // namespace haylen::ui
