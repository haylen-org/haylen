#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <random>
#include <stdexcept>
#include <string>
#include <string_view>

#include "haylen/core/Utf8.hpp"
#include "haylen/text/Document.hpp"
#include "support/AllocationTracker.hpp"

namespace haylen::text {

// Checks the document against a plain string through many random edits of text with characters of every length of UTF-8 and line feeds.
class DocumentTest : public ::testing::Test {
  protected:
    static constexpr std::array<std::string_view, 6> kPieces{"a", "é", "€", "😀", "\n", "line of text\n"};

    [[nodiscard]] std::string randomText(std::size_t length) {
        std::string text;
        std::uniform_int_distribution<std::size_t> pick(0, kPieces.size() - 1);
        for (std::size_t index = 0; index < length; ++index) {
            text += kPieces[pick(random)];
        }

        return text;
    }

    // Moves an offset back to the start of the character that holds it.
    [[nodiscard]] static std::size_t toBoundary(std::string_view text, std::size_t offset) {
        while (offset > 0 && offset < text.size() && (static_cast<unsigned char>(text[offset]) & 0xC0U) == 0x80U) {
            --offset;
        }

        return offset;
    }

    [[nodiscard]] static std::size_t countUtf16(std::string_view text) {
        std::size_t units = 0;
        std::size_t index = 0;
        while (index < text.size()) {
            units += core::Utf8::decode(text, index) > 0xFFFF ? 2U : 1U;
        }

        return units;
    }

    static void expectSame(const Document& document, const std::string& expected) {
        ASSERT_EQ(document.size(), expected.size());
        EXPECT_EQ(document.getText(), expected);
        std::size_t lines = 1;
        for (std::size_t offset = 0; offset < expected.size(); ++offset) {
            if (expected[offset] == '\n') {
                EXPECT_EQ(document.getLineEnd(lines - 1), offset);
                EXPECT_EQ(document.getLineStart(lines), offset + 1);
                EXPECT_EQ(document.getLineOf(offset), lines - 1);
                ++lines;
            }
        }

        EXPECT_EQ(document.getLineCount(), lines);
        EXPECT_EQ(document.count(Document::Unit::CodePoint), core::Utf8::countCodePoints(expected));
        EXPECT_EQ(document.count(Document::Unit::Utf16), countUtf16(expected));
    }

    std::mt19937 random{20261207};
};

TEST_F(DocumentTest, FollowsRandomEditsOfAPlainString) {
    std::string expected = randomText(400);
    Document document(expected);
    for (int edit = 0; edit < 600; ++edit) {
        std::uniform_int_distribution<std::size_t> place(0, expected.size());
        std::size_t begin = toBoundary(expected, place(random));
        std::size_t end = toBoundary(expected, place(random));
        if (begin > end) {
            std::swap(begin, end);
        }

        const std::string inserted = randomText(edit % 7 == 0 ? 300U : static_cast<std::size_t>(edit % 3));
        const Document before = document;
        const std::string beforeText = expected;
        document = document.replace(begin, end, inserted);
        expected.replace(begin, end - begin, inserted);
        ASSERT_EQ(before.getText(), beforeText);
        if (edit % 50 == 0) {
            expectSame(document, expected);
        }
    }

    expectSame(document, expected);
}

TEST_F(DocumentTest, ConvertsPositionsBetweenUnits) {
    const Document document("a€😀\nb");
    EXPECT_EQ(document.convert(4, Document::Unit::Byte, Document::Unit::CodePoint), 2U);
    EXPECT_EQ(document.convert(8, Document::Unit::Byte, Document::Unit::Utf16), 4U);
    EXPECT_EQ(document.convert(4, Document::Unit::Utf16, Document::Unit::Byte), 8U);
    EXPECT_EQ(document.convert(3, Document::Unit::Utf16, Document::Unit::Byte), 4U);
    EXPECT_EQ(document.convert(3, Document::Unit::CodePoint, Document::Unit::Byte), 8U);
    EXPECT_EQ(document.getCodePoint(4), U'😀');
    EXPECT_FALSE(document.isBoundary(2));
    EXPECT_TRUE(document.isBoundary(document.size()));
    EXPECT_THROW(static_cast<void>(document.convert(2, Document::Unit::Byte, Document::Unit::CodePoint)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(document.convert(20, Document::Unit::Byte, Document::Unit::CodePoint)), std::out_of_range);
}

TEST_F(DocumentTest, RefusesTextThatIsNotUtf8AndCutCharacters) {
    EXPECT_THROW(Document(std::string_view("\xC3", 1)), std::invalid_argument);
    const Document document("é");
    EXPECT_THROW(static_cast<void>(document.replace(1, 2, "x")), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(document.replace(0, 0, std::string_view("\xFF", 1))), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(document.getLineStart(1)), std::out_of_range);
}

// A long text finds any line through its tree, and reading the same range again into the same string allocates nothing.
TEST_F(DocumentTest, FindsLinesOfALongTextAndReadsWithoutAllocating) {
    std::string expected;
    for (int line = 0; line < 20000; ++line) {
        expected += "local value" + std::to_string(line) + " = " + std::to_string(line * 7) + "\n";
    }

    const Document document(expected);
    EXPECT_EQ(document.getLineCount(), 20001U);
    EXPECT_EQ(document.getLine(12345), "local value12345 = 86415");
    EXPECT_EQ(document.getLineOf(document.getLineStart(19999) + 3), 19999U);

    std::string output;
    document.appendText(document.getLineStart(100), document.getLineEnd(140), output);
    output.clear();
    const test::AllocationTracker tracker;
    document.appendText(document.getLineStart(100), document.getLineEnd(140), output);
    EXPECT_EQ(tracker.getTotal(), 0U);
    EXPECT_EQ(output, expected.substr(document.getLineStart(100), document.getLineEnd(140) - document.getLineStart(100)));
}

} // namespace haylen::text
