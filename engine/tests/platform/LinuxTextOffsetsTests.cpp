#include <gtest/gtest.h>

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "haylen/platform/AccessibilityElement.hpp"
#include "platform/linux/LinuxTextOffsets.hpp"

namespace haylen::platform {

// A field of two lines whose characters take more than one code point each, an accented letter of a letter and its mark and an emoji with its skin tone, as AT-SPI counts them in code points.
class LinuxTextOffsetsTest : public ::testing::Test {
  protected:
    using Range = LinuxTextOffsets::Range;
    using Unit = LinuxTextOffsets::Unit;

    // The characters are "N", "e" with its mark, a space, the emoji, the break of the line, "o" and "k", which start at the code points 0, 1, 3, 4, 6, 7 and 8 of 9.
    AccessibilityElement field = makeField("Ne\u0301 \U0001F44B\U0001F3FD\nok", {1, 3, 1, 8, 1, 1, 1}, {0, 3, 5}, {0, 5}, 7);

    static AccessibilityElement makeField(std::string value, std::vector<std::uint32_t> graphemes, std::vector<std::uint32_t> wordStarts, std::vector<std::uint32_t> lineStarts, std::uint32_t caret) {
        AccessibilityElement element{.id = 1, .role = AccessibilityElement::Role::TextField, .label = "Name", .value = std::move(value)};
        element.actions = AccessibilityElement::SetSelection | AccessibilityElement::ReplaceText;
        element.text = {.graphemes = std::move(graphemes), .wordStarts = std::move(wordStarts), .lineStarts = std::move(lineStarts), .selectionStart = caret, .selectionEnd = caret};
        return element;
    }
};

TEST_F(LinuxTextOffsetsTest, CountsCodePointsAndFindsTheCharacterOfEachPlace) {
    const LinuxTextOffsets text(field);

    EXPECT_EQ(text.getLength(), 9);
    EXPECT_EQ(text.getCharacterCount(), 7U);
    EXPECT_EQ(text.getCaret(), 9);
    EXPECT_EQ(text.toCharacter(2), 1U);
    EXPECT_EQ(text.toCharacterAfter(2), 2U);
    EXPECT_EQ(text.toCharacter(4), 3U);
    EXPECT_EQ(text.toCharacterAfter(4), 3U);
    EXPECT_EQ(text.toCharacter(9), 7U);
    EXPECT_EQ(text.toCharacter(-1), 7U);
}

TEST_F(LinuxTextOffsetsTest, ReadsTheTextAndTheCodePointsOfAPlace) {
    const LinuxTextOffsets text(field);

    EXPECT_EQ(text.getText({.start = 1, .end = 3}), "e\u0301");
    EXPECT_EQ(text.getText({.start = 4, .end = -1}), "\U0001F44B\U0001F3FD\nok");
    EXPECT_EQ(text.getText({.start = 5, .end = 2}), "");
    EXPECT_EQ(text.getCodePoint(5), U'\U0001F3FD');
    EXPECT_EQ(text.getCodePoint(9), U'\0');
}

TEST_F(LinuxTextOffsetsTest, MovesByCharactersWordsLinesSentencesAndParagraphs) {
    const LinuxTextOffsets text(field);

    EXPECT_EQ(text.getRange(Unit::Character, 2, 0), (Range{.start = 1, .end = 3}));
    EXPECT_EQ(text.getRange(Unit::Character, 9, 0), (Range{.start = 9, .end = 9}));
    EXPECT_EQ(text.getRange(Unit::Character, 9, -1), (Range{.start = 8, .end = 9}));
    EXPECT_EQ(text.getRange(Unit::Word, 4, 0), (Range{.start = 4, .end = 7}));
    EXPECT_EQ(text.getRange(Unit::Word, 4, -1), (Range{.start = 0, .end = 4}));
    EXPECT_EQ(text.getRange(Unit::Word, 4, 1), (Range{.start = 7, .end = 9}));
    EXPECT_EQ(text.getRange(Unit::Word, 8, 1), (Range{.start = 9, .end = 9}));
    EXPECT_EQ(text.getRange(Unit::Word, 0, -1), (Range{.start = 0, .end = 0}));
    EXPECT_EQ(text.getRange(Unit::Line, 2, 0), (Range{.start = 0, .end = 7}));
    EXPECT_EQ(text.getRange(Unit::Line, 2, 1), (Range{.start = 7, .end = 9}));
    EXPECT_EQ(text.getRange(Unit::Line, 9, 0), (Range{.start = 7, .end = 9}));
    EXPECT_EQ(text.getRange(Unit::Sentence, 5, 0), (Range{.start = 0, .end = 9}));
    EXPECT_EQ(text.getRange(Unit::Paragraph, 0, 0), (Range{.start = 0, .end = 7}));
    EXPECT_EQ(text.getRange(Unit::Paragraph, 0, 1), (Range{.start = 7, .end = 9}));
}

TEST_F(LinuxTextOffsetsTest, TakesTheBoundariesAndGranularitiesOfAtSpi) {
    EXPECT_EQ(LinuxTextOffsets::fromBoundary(0), Unit::Character);
    EXPECT_EQ(LinuxTextOffsets::fromBoundary(2), Unit::Word);
    EXPECT_EQ(LinuxTextOffsets::fromBoundary(3), Unit::Sentence);
    EXPECT_EQ(LinuxTextOffsets::fromBoundary(6), Unit::Line);
    EXPECT_EQ(LinuxTextOffsets::fromBoundary(7), std::nullopt);
    EXPECT_EQ(LinuxTextOffsets::fromGranularity(4), Unit::Paragraph);
    EXPECT_EQ(LinuxTextOffsets::fromGranularity(5), std::nullopt);
}

TEST_F(LinuxTextOffsetsTest, TellsTheRunOfCharactersThatAnUpdateReplaced) {
    const AccessibilityElement edited = makeField("Ne\u0301 ok", {1, 3, 1, 1, 1}, {0, 3}, {0}, 3);
    const LinuxTextOffsets::Change change = LinuxTextOffsets::compare(field, edited);

    ASSERT_TRUE(change.removed.has_value());
    EXPECT_EQ(change.removed->start, 4);
    EXPECT_EQ(change.removed->length, 3);
    EXPECT_EQ(change.removed->text, "\U0001F44B\U0001F3FD\n");
    EXPECT_FALSE(change.inserted.has_value());
    EXPECT_EQ(change.caret, 4);
    EXPECT_FALSE(change.selectionChanged);
}

TEST_F(LinuxTextOffsetsTest, TellsTheTextOfAFieldThatWasEmpty) {
    const AccessibilityElement empty = makeField("", {}, {}, {}, 0);
    const AccessibilityElement typed = makeField("a", {1}, {0}, {0}, 1);
    const LinuxTextOffsets::Change change = LinuxTextOffsets::compare(empty, typed);

    EXPECT_TRUE(LinuxTextOffsets::hasText(empty));
    EXPECT_EQ(LinuxTextOffsets(empty).getRange(Unit::Word, 0, 0), (Range{}));
    EXPECT_FALSE(change.removed.has_value());
    ASSERT_TRUE(change.inserted.has_value());
    EXPECT_EQ(change.inserted->start, 0);
    EXPECT_EQ(change.inserted->length, 1);
    EXPECT_EQ(change.inserted->text, "a");
    EXPECT_EQ(change.caret, 1);
}

TEST_F(LinuxTextOffsetsTest, TellsAChangedSelectionOnlyWhileTextIsSelected) {
    AccessibilityElement selected = field;
    selected.text.selectionStart = 1;
    selected.text.selectionEnd = 3;
    const LinuxTextOffsets::Change selecting = LinuxTextOffsets::compare(field, selected);
    EXPECT_TRUE(selecting.selectionChanged);
    EXPECT_EQ(selecting.caret, 4);
    EXPECT_FALSE(selecting.removed.has_value());

    AccessibilityElement moved = field;
    moved.text.selectionStart = 2;
    moved.text.selectionEnd = 2;
    const LinuxTextOffsets::Change moving = LinuxTextOffsets::compare(field, moved);
    EXPECT_FALSE(moving.selectionChanged);
    EXPECT_EQ(moving.caret, 3);
}

TEST_F(LinuxTextOffsetsTest, LeavesOutAnElementWithoutTextOrTextActions) {
    const AccessibilityElement label{.id = 2, .role = AccessibilityElement::Role::Text, .label = "Score", .value = "12"};

    EXPECT_FALSE(LinuxTextOffsets::hasText(label));
    EXPECT_EQ(LinuxTextOffsets(label).getText({.start = 0, .end = -1}), "");
}

} // namespace haylen::platform
