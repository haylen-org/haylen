#include <gtest/gtest.h>

#include <stdexcept>
#include <vector>

#include "haylen/text/ChangeSet.hpp"
#include "haylen/text/Document.hpp"
#include "haylen/text/Selection.hpp"

namespace haylen::text {

class SelectionTest : public ::testing::Test {};

TEST_F(SelectionTest, SortsAndMergesRangesAndKeepsTheMainRange) {
    const Selection selection({{.anchor = 8, .head = 10}, {.anchor = 2, .head = 4}, {.anchor = 5, .head = 3}}, 2);
    ASSERT_EQ(selection.size(), 2U);
    EXPECT_EQ(selection.getRanges()[0].getFrom(), 2U);
    EXPECT_EQ(selection.getRanges()[0].getTo(), 5U);
    EXPECT_EQ(selection.getMainIndex(), 0U);
    EXPECT_EQ(selection.getMain().getTo(), 5U);
    EXPECT_THROW(Selection({}, 0), std::invalid_argument);
    EXPECT_THROW(Selection({{.anchor = 1, .head = 1}}, 3), std::out_of_range);
}

TEST_F(SelectionTest, MapsThroughChangesAndForgetsGoalColumns) {
    const Selection selection({{.anchor = 2, .head = 2, .goalColumn = 7}, {.anchor = 6, .head = 9}});
    const Selection mapped = selection.map(ChangeSet(10, {{.from = 2, .to = 2, .text = "ab"}, {.from = 7, .to = 8, .text = ""}}));
    EXPECT_EQ(mapped.getRanges()[0], (Selection::Range{.anchor = 4, .head = 4}));
    EXPECT_EQ(mapped.getRanges()[1], (Selection::Range{.anchor = 8, .head = 10}));
}

// A rectangle takes the same columns on every line, counting a tab to its next stop, and a short line gets a caret at its end.
TEST_F(SelectionTest, MakesARectangleOfColumns) {
    const Document document("abcdef\n\tgh\nx\nabcdefgh");
    const Selection rectangle = Selection::rectangle(document, 0, 2, 3, 5, 4);
    ASSERT_EQ(rectangle.size(), 4U);
    EXPECT_EQ(document.getText(rectangle.getRanges()[0].getFrom(), rectangle.getRanges()[0].getTo()), "cde");
    EXPECT_EQ(document.getText(rectangle.getRanges()[1].getFrom(), rectangle.getRanges()[1].getTo()), "g");
    EXPECT_TRUE(rectangle.getRanges()[2].empty());
    EXPECT_EQ(rectangle.getRanges()[2].head, document.getLineEnd(2));
    EXPECT_EQ(rectangle.getMainIndex(), 3U);
    EXPECT_EQ(Selection::getColumn(document, document.getLineStart(1) + 1, 4), 4U);
    EXPECT_TRUE(rectangle.fits(document));
    EXPECT_FALSE(Selection::cursor(40).fits(document));
}

} // namespace haylen::text
