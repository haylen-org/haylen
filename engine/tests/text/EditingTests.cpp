#include <gtest/gtest.h>

#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/text/Selection.hpp"
#include "haylen/text/Transaction.hpp"
#include "support/AllocationTracker.hpp"
#include "text/CharacterSet.hpp"
#include "text/Editing.hpp"

namespace haylen::text {

// Edits the text of a field through the commands of the keyboard, a mouse and a finger, without a layout, so the caret moves in reading order.
class EditingTest : public ::testing::Test {
  protected:
    using Command = Editing::Command;

    [[nodiscard]] std::string getText() const {
        return editing.getDocument().getText();
    }

    [[nodiscard]] std::size_t getCaret() const {
        return editing.getSelection().getMain().head;
    }

    Editing::Result run(Command command, bool extend = false, std::string_view clipboard = {}) {
        return editing.run(command, extend, {.clipboard = clipboard, .time = time});
    }

    Editing editing;
    double time = 0.0;
};

// Typing quickly joins one step of undo, a pause starts the next one, and redo brings the text back with its caret.
TEST_F(EditingTest, UndoesTypingByItsPauses) {
    editing.insert("Hel", time);
    time += 0.1;
    editing.insert("lo", time);
    time += 2.0;
    editing.insert(" there", time);
    ASSERT_EQ(getText(), "Hello there");

    EXPECT_TRUE(run(Command::Undo).textChanged);
    EXPECT_EQ(getText(), "Hello");
    EXPECT_EQ(getCaret(), 5U);

    run(Command::Undo);
    EXPECT_EQ(getText(), "");
    EXPECT_FALSE(run(Command::Undo).isChanged());

    run(Command::Redo);
    EXPECT_EQ(getText(), "Hello");
    EXPECT_EQ(getCaret(), 5U);
}

// A field of one line turns the line breaks it receives into spaces, a field of many keeps them as line feeds, and a limit keeps the first characters that fit.
TEST_F(EditingTest, KeepsLinesAndTheLengthLimitOfTheField) {
    editing.insert("one\r\ntwo\nthree", time);
    EXPECT_EQ(getText(), "one two three");

    Editing lines({.multiline = true});
    lines.insert("one\r\ntwo\rthree", time);
    EXPECT_EQ(lines.getDocument().getText(), "one\ntwo\nthree");

    Editing limited({.maxLength = 4});
    limited.insert("ab", time);
    EXPECT_TRUE(limited.insert("cdé€", time).textChanged);
    EXPECT_EQ(limited.getDocument().getText(), "abcd");
    EXPECT_FALSE(limited.insert("x", time).isChanged());

    // Text that replaces a selection takes the room of what it replaces.
    limited.press({1}, 1, false);
    limited.press({3}, 1, true);
    limited.insert("éé", time);
    EXPECT_EQ(limited.getDocument().getText(), "aééd");
}

// A field that names its characters leaves out the others of what it types, pastes or takes from the platform, before its limit counts, tells them once, and keeps the caret beside the character that it followed.
TEST_F(EditingTest, LeavesOutTheCharactersThatTheFieldDoesNotTake) {
    Editing digits({.maxLength = 4, .allowed = std::make_shared<const CharacterSet>("0-9")});
    digits.insert("1a2 b3", time);
    EXPECT_EQ(digits.getDocument().getText(), "123");
    EXPECT_EQ(digits.takeRefused(), "a b");
    EXPECT_EQ(digits.takeRefused(), "");
    EXPECT_FALSE(digits.insert("x", time).isChanged());
    EXPECT_EQ(digits.takeRefused(), "x");

    digits.take("1x923", 3, 3, time);
    EXPECT_EQ(digits.getDocument().getText(), "1923");
    EXPECT_EQ(digits.getSelection().getMain().head, 2U);

    Editing lines({.multiline = true, .allowed = std::make_shared<const CharacterSet>("a-z")});
    lines.insert("ab\ncd!", time);
    EXPECT_EQ(lines.getDocument().getText(), "ab\ncd");
}

// Backspace and delete take a whole character, a letter with its marks or an emoji with its skin tone, and never leave half of one.
TEST_F(EditingTest, DeletesWholeCharacters) {
    const std::string value = "a\xF0\x9F\x91\x8D\xF0\x9F\x8F\xBD"
                              "e\xCC\x81";
    editing.reset(value);
    run(Command::DeleteBackward);
    EXPECT_EQ(getText(), "a\xF0\x9F\x91\x8D\xF0\x9F\x8F\xBD");
    run(Command::DeleteBackward);
    EXPECT_EQ(getText(), "a");

    editing.reset(value);
    run(Command::MoveDocumentStart);
    run(Command::MoveRight);
    run(Command::DeleteForward);
    EXPECT_EQ(getText(), "ae\xCC\x81");
}

// Words end at spaces and punctuation, and a word move forward stops at the end of the next word, while a word delete takes what the move covers.
TEST_F(EditingTest, MovesAndDeletesByWords) {
    editing.reset("open the file.txt now");
    run(Command::MoveDocumentStart);
    run(Command::MoveWordForward);
    EXPECT_EQ(getCaret(), 4U);
    run(Command::MoveWordForward);
    EXPECT_EQ(getCaret(), 8U);
    run(Command::MoveWordForward);
    EXPECT_EQ(getCaret(), 13U);

    run(Command::MoveDocumentEnd);
    run(Command::DeleteWordBackward);
    EXPECT_EQ(getText(), "open the file.txt ");
    run(Command::DeleteWordBackward);
    EXPECT_EQ(getText(), "open the file.");
}

// The punctuation of every script ends a word, so a walk or a delete by word takes no paragraph of Chinese and a double click leaves curly quotes and dashes alone, while an apostrophe, an underscore and an emoji stay what they are to a word.
TEST_F(EditingTest, EndsWordsAtThePunctuationOfEveryScript) {
    struct Case {
        std::string text;
        std::string word;
        std::string left;
    };

    // The last word, which a double click inside it selects and a walk by words from the end enters and leaves, and what a delete by word from the end leaves.
    const std::vector<Case> cases{
        {"\u201Cword\u201D", "word", "\u201C"}, {"\u6E2F\u53E3\u3002\u706F\u5854", "\u706F\u5854", "\u6E2F\u53E3\u3002"}, {"\u300C\u6E2F\u300D\u3001\u706F\u53F0", "\u706F\u53F0", "\u300C\u6E2F\u300D\u3001"}, {"pier\u2014tide", "tide", "pier\u2014"}, {"\u00BFlisto", "listo", "\u00BF"}, {"we don\u2019t", "don\u2019t", "we "}, {"we don't", "don't", "we "}, {"old_pier", "old_pier", ""}, {"tide \U0001F41F", "\U0001F41F", "tide "},
    };

    for (const Case& each : cases) {
        editing.reset(each.text);
        const std::size_t start = each.text.rfind(each.word);
        editing.press({start}, 2, false);
        EXPECT_EQ(editing.getSelection().getMain(), (Selection::Range{.anchor = start, .head = start + each.word.size()})) << each.text;
        run(Command::MoveDocumentEnd);
        run(Command::MoveWordBackward);
        EXPECT_EQ(getCaret(), start) << each.text;
        run(Command::MoveWordForward);
        EXPECT_EQ(getCaret(), start + each.word.size()) << each.text;
        run(Command::MoveDocumentEnd);
        run(Command::DeleteWordBackward);
        EXPECT_EQ(getText(), each.left) << each.text;
    }
}

// A pasted token is one long word, whose line a double click and a delete split into characters a few times and not once for each letter.
TEST_F(EditingTest, TakesALongWordInOneWalkOverItsLine) {
    std::string token(5000, 'a');
    token.insert(2500, "e\xCC\x81");
    editing.reset(token + " end");

    const test::AllocationTracker tracker;
    editing.press({1000}, 2, false);
    EXPECT_EQ(editing.getSelection().getMain(), (Selection::Range{.anchor = 0, .head = token.size()}));
    run(Command::MoveDocumentStart);
    run(Command::DeleteWordForward);
    EXPECT_EQ(getText(), " end");
    EXPECT_LT(tracker.getAllocations(), 1000U);
}

// A move without Shift collapses a selection to the side it goes to, and with Shift it moves the head and keeps the anchor.
TEST_F(EditingTest, CollapsesOrExtendsTheSelection) {
    editing.reset("abcdef");
    editing.press({1}, 1, false);
    editing.press({4}, 1, true);
    run(Command::MoveLeft);
    EXPECT_EQ(editing.getSelection().getMain(), (Selection::Range{.anchor = 1, .head = 1}));

    run(Command::MoveRight, true);
    run(Command::MoveRight, true);
    EXPECT_EQ(editing.getSelection().getMain(), (Selection::Range{.anchor = 1, .head = 3}));
    run(Command::MoveRight);
    EXPECT_EQ(getCaret(), 3U);
}

// Two clicks select a word and three select the line, and a drag after them grows the selection by whole words or lines.
TEST_F(EditingTest, SelectsWordsAndLinesByClicks) {
    Editing lines({.multiline = true});
    lines.reset("first line here\nsecond line");
    lines.press({7}, 2, false);
    EXPECT_EQ(lines.getSelection().getMain(), (Selection::Range{.anchor = 6, .head = 10}));
    lines.drag({13});
    EXPECT_EQ(lines.getSelection().getMain(), (Selection::Range{.anchor = 6, .head = 15}));
    lines.drag({1});
    EXPECT_EQ(lines.getSelection().getMain(), (Selection::Range{.anchor = 10, .head = 0}));

    lines.press({20}, 3, false);
    EXPECT_EQ(lines.getSelection().getMain(), (Selection::Range{.anchor = 16, .head = 27}));

    editing.reset("one line");
    editing.press({2}, 3, false);
    EXPECT_EQ(editing.getSelection().getMain(), (Selection::Range{.anchor = 0, .head = 8}));
}

// A cut hands the selection to the clipboard and deletes it, a paste types it at the caret as one step of undo, and a secret field never hands its text over.
TEST_F(EditingTest, CutsCopiesAndPastes) {
    editing.reset("hello world");
    editing.press({0}, 2, false);
    const Editing::Result cut = run(Command::Cut);
    ASSERT_TRUE(cut.copied);
    EXPECT_EQ(*cut.copied, "hello");
    EXPECT_EQ(getText(), " world");

    run(Command::MoveDocumentEnd);
    run(Command::Paste, false, "!\nagain");
    EXPECT_EQ(getText(), " world! again");
    run(Command::Undo);
    EXPECT_EQ(getText(), " world");

    Editing secret({.secret = true});
    secret.reset("password");
    secret.run(Command::SelectAll, false, {});
    EXPECT_FALSE(secret.run(Command::Copy, false, {}).copied);
    EXPECT_FALSE(secret.run(Command::Cut, false, {}).isChanged());
    EXPECT_EQ(secret.getDocument().getText(), "password");
}

// An edit of a native field replaces its range and keeps the selection it reports, and a range inside a character is refused.
TEST_F(EditingTest, ReplacesRangesOfANativeField) {
    editing.reset("caf");
    const Editing::Result result = editing.replace(3, 3, "é", Selection::cursor(5), Transaction::Kind::Typing, time);
    EXPECT_TRUE(result.textChanged);
    EXPECT_EQ(getText(), "café");
    EXPECT_EQ(getCaret(), 5U);

    EXPECT_THROW(static_cast<void>(editing.replace(4, 5, "e", Selection::cursor(4), Transaction::Kind::Typing, time)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(editing.select(Selection::cursor(4))), std::invalid_argument);
}

// The whole text that a native field reports is one edit within the length limit, with its selection in code points, so undo steps back by what the platform changed alone.
TEST_F(EditingTest, TakesTheWholeTextOfANativeFieldAsOneEdit) {
    editing.setOptions({.maxLength = 6});
    editing.reset("café");
    time += 2.0;
    EXPECT_TRUE(editing.take("cafés au lait", 5, 5, time).textChanged);
    EXPECT_EQ(getText(), "cafés ");
    EXPECT_EQ(getCaret(), 6U) << "The caret after the fifth character lies after the two bytes of the accent.";

    EXPECT_FALSE(editing.take("cafés ", 0, 6, time).textChanged);
    EXPECT_EQ(editing.getSelection().getMain().anchor, 0U);
    EXPECT_EQ(editing.getSelection().getMain().head, 7U);

    run(Command::Undo);
    EXPECT_EQ(getText(), "café");
}

// Two carets in one word or line reach for the same text when they delete to its start or its end, which goes once.
TEST_F(EditingTest, DeletesTheTextThatTwoCaretsShareOnce) {
    const Selection carets({{.anchor = 6, .head = 6}, {.anchor = 8, .head = 8}});
    // clang-format off
    const auto erase = [this, &carets](Command command) {
        editing.reset("");
        editing.reset("one three");
        editing.select(carets);
        run(command);
        return getText();
    };
    // clang-format on

    EXPECT_EQ(erase(Command::DeleteWordBackward), "one e");
    EXPECT_EQ(erase(Command::DeleteWordForward), "one th");
    EXPECT_EQ(erase(Command::DeleteLineBackward), "e");
}

} // namespace haylen::text
