#include <gtest/gtest.h>

#include <optional>
#include <string>
#include <string_view>

#include "haylen/text/ChangeSet.hpp"
#include "haylen/text/Document.hpp"
#include "haylen/text/Selection.hpp"
#include "ui/editing/CodeTyping.hpp"

namespace haylen::ui {

class CodeTypingTest : public ::testing::Test {
  protected:
    // The text after an edit, with the first range of the selection after it.
    struct Typed {
        std::string text{};
        std::size_t anchor = 0;
        std::size_t head = 0;

        friend bool operator==(const Typed&, const Typed&) = default;
    };

    [[nodiscard]] static Typed apply(const text::Document& document, const std::optional<CodeTyping::Edit>& edit) {
        EXPECT_TRUE(edit.has_value());
        if (!edit) {
            return {};
        }

        const text::Document after = text::ChangeSet(document.size(), edit->changes).apply(document);
        const text::Selection::Range& range = edit->after.getRanges().front();
        return {.text = after.getText(), .anchor = range.anchor, .head = range.head};
    }

    [[nodiscard]] static Typed type(std::string_view value, std::size_t anchor, std::size_t head, char32_t typed) {
        const text::Document document(value);
        return apply(document, CodeTyping::type(document, text::Selection({{.anchor = anchor, .head = head}}), typed, {}));
    }

    [[nodiscard]] static bool typesPlain(std::string_view value, std::size_t caret, char32_t typed) {
        const text::Document document(value);
        return !CodeTyping::type(document, text::Selection::cursor(caret), typed, {}).has_value();
    }
};

// A new line keeps the indentation of its line, indents once more after an opening bracket and moves the closer of an empty pair to a line of its own.
TEST_F(CodeTypingTest, IndentsANewLine) {
    EXPECT_EQ(type("  call(", 7, 7, U'\n'), (Typed{.text = "  call(\n      ", .anchor = 14, .head = 14}));
    EXPECT_EQ(type("  x = 1", 7, 7, U'\n'), (Typed{.text = "  x = 1\n  ", .anchor = 10, .head = 10}));
    EXPECT_EQ(type("f()", 2, 2, U'\n'), (Typed{.text = "f(\n    \n)", .anchor = 7, .head = 7}));
}

// An opener types its closer where nothing joins the caret, a closer after the caret is typed over, and a quote after a letter types alone.
TEST_F(CodeTypingTest, ClosesPairsAndTypesOverTheirClosers) {
    EXPECT_EQ(type("", 0, 0, U'('), (Typed{.text = "()", .anchor = 1, .head = 1}));
    EXPECT_EQ(type("()", 1, 1, U')'), (Typed{.text = "()", .anchor = 2, .head = 2}));
    EXPECT_EQ(type("x = ", 4, 4, U'"'), (Typed{.text = "x = \"\"", .anchor = 5, .head = 5}));
    EXPECT_TRUE(typesPlain("don", 3, U'\''));
    EXPECT_TRUE(typesPlain("word", 0, U'('));
    EXPECT_TRUE(typesPlain("word", 4, U'x'));
}

// A bracket or a quote typed over a selection wraps it and keeps it selected.
TEST_F(CodeTypingTest, WrapsASelectionInAPair) {
    EXPECT_EQ(type("word", 0, 4, U'"'), (Typed{.text = "\"word\"", .anchor = 1, .head = 5}));
    EXPECT_EQ(type("word", 4, 0, U'['), (Typed{.text = "[word]", .anchor = 5, .head = 1}));
}

// A tab moves a caret to the next stop, and a selection over several lines indents each of them.
TEST_F(CodeTypingTest, IndentsWithTab) {
    EXPECT_EQ(type("ab", 1, 1, U'\t'), (Typed{.text = "a   b", .anchor = 4, .head = 4}));
    EXPECT_EQ(type("a\nb\nc", 0, 3, U'\t'), (Typed{.text = "    a\n    b\nc", .anchor = 4, .head = 11}));
}

// A backspace between an empty pair removes both, and only when every caret stands in one.
TEST_F(CodeTypingTest, ErasesAnEmptyPair) {
    const text::Document pair("()");
    EXPECT_EQ(apply(pair, CodeTyping::erasePair(pair, text::Selection::cursor(1), {})), (Typed{.text = "", .anchor = 0, .head = 0}));

    const text::Document filled("(x)");
    EXPECT_FALSE(CodeTyping::erasePair(filled, text::Selection::cursor(1), {}).has_value());
    EXPECT_FALSE(CodeTyping::erasePair(pair, text::Selection::cursor(1), {.pairs = false}).has_value());
}

// A character that another input typed before the caret gets the edit that typing it in the editor makes.
TEST_F(CodeTypingTest, FollowsACharacterThatAnotherInputTyped) {
    const text::Document line("f(\n)");
    EXPECT_EQ(apply(line, CodeTyping::follow(line, text::Selection::cursor(3), U'\n', {})), (Typed{.text = "f(\n    \n)", .anchor = 7, .head = 7}));

    const text::Document opened("(");
    EXPECT_EQ(apply(opened, CodeTyping::follow(opened, text::Selection::cursor(1), U'(', {})), (Typed{.text = "()", .anchor = 1, .head = 1}));

    const text::Document doubled("())");
    EXPECT_EQ(apply(doubled, CodeTyping::follow(doubled, text::Selection::cursor(2), U')', {})), (Typed{.text = "()", .anchor = 2, .head = 2}));

    const text::Document plain("a\n");
    EXPECT_FALSE(CodeTyping::follow(plain, text::Selection::cursor(2), U'\n', {}).has_value());
}

} // namespace haylen::ui
