#include <gtest/gtest.h>

#include <string>

#include "haylen/text/Document.hpp"
#include "text/EditingWindow.hpp"

namespace haylen::text {

// Finds the part of a document that crosses to the native text input, and maps the edits of the platform back.
class EditingWindowTest : public ::testing::Test {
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
TEST_F(EditingWindowTest, TakesTheParagraphsAroundTheSelection) {
    const Document shortText("one\ntwo");
    EXPECT_EQ(EditingWindow::find(shortText, 1, 1, 16), EditingWindow(0, 7));

    const Document lines("aaaa\nbbbb\ncccc\ndddd\neeee");
    const EditingWindow window = EditingWindow::find(lines, 11, 12, 14);
    EXPECT_EQ(window, EditingWindow(5, 19));
    EXPECT_EQ(lines.getText(window.getBegin(), window.getEnd()), "bbbb\ncccc\ndddd");
}

// A paragraph longer than the bound keeps the selection with text on both sides, cut at the starts of characters.
TEST_F(EditingWindowTest, CutsAParagraphLongerThanTheBound) {
    const std::string line = repeat("é", 100);
    const Document document(line);
    const EditingWindow window = EditingWindow::find(document, 100, 102, 11);
    EXPECT_EQ(window, EditingWindow(90, 112));
    EXPECT_TRUE(document.isBoundary(window.getBegin()));
    EXPECT_TRUE(document.isBoundary(window.getEnd()));
}

// The platform reports the whole window, and the change keeps what both share, never splitting a character whose bytes start alike.
TEST_F(EditingWindowTest, MapsAnEditOfThePlatformToOneChange) {
    const Document document("first\ncafé au lait\nlast");
    const EditingWindow window(6, 19);
    const ChangeSet::Change typed = window.diff(document, "café au laits");
    EXPECT_EQ(typed, (ChangeSet::Change{.from = 19, .to = 19, .text = "s"}));

    const ChangeSet::Change accent = window.diff(document, "cafè au lait");
    EXPECT_EQ(accent, (ChangeSet::Change{.from = 9, .to = 11, .text = "è"}));

    const ChangeSet::Change removed = window.diff(document, "café lait");
    EXPECT_EQ(removed, (ChangeSet::Change{.from = 12, .to = 15, .text = ""}));
}

} // namespace haylen::text
