#include <gtest/gtest.h>

#include <optional>
#include <stdexcept>
#include <string>

#include "haylen/text/Selection.hpp"
#include "haylen/text/Transaction.hpp"
#include "ui/editing/TextEditing.hpp"

namespace haylen::ui {

// Edits the text of a field through the commands of the keyboard, a mouse and a finger, without a layout, so the caret moves in reading order.
class TextEditingTest : public ::testing::Test {
  protected:
    using Command = TextEditing::Command;
    using Keys = TextEditing::Keys;

    [[nodiscard]] static KeyEvent key(input::Key value, input::KeyModifiers modifiers = {}) {
        return {.key = value, .modifiers = modifiers};
    }

    [[nodiscard]] std::string getText() const {
        return editing.getDocument().getText();
    }

    [[nodiscard]] std::size_t getCaret() const {
        return editing.getSelection().getMain().head;
    }

    TextEditing::Result run(Command command, bool extend = false, std::string_view clipboard = {}) {
        return editing.run(command, extend, {.clipboard = clipboard, .time = time});
    }

    TextEditing editing;
    double time = 0.0;
};

// Typing quickly joins one step of undo, a pause starts the next one, and redo brings the text back with its caret.
TEST_F(TextEditingTest, UndoesTypingByItsPauses) {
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
TEST_F(TextEditingTest, KeepsLinesAndTheLengthLimitOfTheField) {
    editing.insert("one\r\ntwo\nthree", time);
    EXPECT_EQ(getText(), "one two three");

    TextEditing lines({.multiline = true});
    lines.insert("one\r\ntwo\rthree", time);
    EXPECT_EQ(lines.getDocument().getText(), "one\ntwo\nthree");

    TextEditing limited({.maxLength = 4});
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

// Backspace and delete take a whole character, a letter with its marks or an emoji with its skin tone, and never leave half of one.
TEST_F(TextEditingTest, DeletesWholeCharacters) {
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
TEST_F(TextEditingTest, MovesAndDeletesByWords) {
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

// A move without Shift collapses a selection to the side it goes to, and with Shift it moves the head and keeps the anchor.
TEST_F(TextEditingTest, CollapsesOrExtendsTheSelection) {
    editing.reset("abcdef");
    editing.press({1}, 1, false);
    editing.press({4}, 1, true);
    run(Command::MoveLeft);
    EXPECT_EQ(editing.getSelection().getMain(), (text::Selection::Range{.anchor = 1, .head = 1}));

    run(Command::MoveRight, true);
    run(Command::MoveRight, true);
    EXPECT_EQ(editing.getSelection().getMain(), (text::Selection::Range{.anchor = 1, .head = 3}));
    run(Command::MoveRight);
    EXPECT_EQ(getCaret(), 3U);
}

// Two clicks select a word and three select the line, and a drag after them grows the selection by whole words or lines.
TEST_F(TextEditingTest, SelectsWordsAndLinesByClicks) {
    TextEditing lines({.multiline = true});
    lines.reset("first line here\nsecond line");
    lines.press({7}, 2, false);
    EXPECT_EQ(lines.getSelection().getMain(), (text::Selection::Range{.anchor = 6, .head = 10}));
    lines.drag({13});
    EXPECT_EQ(lines.getSelection().getMain(), (text::Selection::Range{.anchor = 6, .head = 15}));
    lines.drag({1});
    EXPECT_EQ(lines.getSelection().getMain(), (text::Selection::Range{.anchor = 10, .head = 0}));

    lines.press({20}, 3, false);
    EXPECT_EQ(lines.getSelection().getMain(), (text::Selection::Range{.anchor = 16, .head = 27}));

    editing.reset("one line");
    editing.press({2}, 3, false);
    EXPECT_EQ(editing.getSelection().getMain(), (text::Selection::Range{.anchor = 0, .head = 8}));
}

// A cut hands the selection to the clipboard and deletes it, a paste types it at the caret as one step of undo, and a secret field never hands its text over.
TEST_F(TextEditingTest, CutsCopiesAndPastes) {
    editing.reset("hello world");
    editing.press({0}, 2, false);
    const TextEditing::Result cut = run(Command::Cut);
    ASSERT_TRUE(cut.copied);
    EXPECT_EQ(*cut.copied, "hello");
    EXPECT_EQ(getText(), " world");

    run(Command::MoveDocumentEnd);
    run(Command::Paste, false, "!\nagain");
    EXPECT_EQ(getText(), " world! again");
    run(Command::Undo);
    EXPECT_EQ(getText(), " world");

    TextEditing secret({.secret = true});
    secret.reset("password");
    secret.run(Command::SelectAll, false, {});
    EXPECT_FALSE(secret.run(Command::Copy, false, {}).copied);
    EXPECT_FALSE(secret.run(Command::Cut, false, {}).isChanged());
    EXPECT_EQ(secret.getDocument().getText(), "password");
}

// An edit of a native field replaces its range and keeps the selection it reports, and a range inside a character is refused.
TEST_F(TextEditingTest, ReplacesRangesOfANativeField) {
    editing.reset("caf");
    const TextEditing::Result result = editing.replace(3, 3, "é", text::Selection::cursor(5), text::Transaction::Kind::Typing, time);
    EXPECT_TRUE(result.textChanged);
    EXPECT_EQ(getText(), "café");
    EXPECT_EQ(getCaret(), 5U);

    EXPECT_THROW(static_cast<void>(editing.replace(4, 5, "e", text::Selection::cursor(4), text::Transaction::Kind::Typing, time)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(editing.select(text::Selection::cursor(4))), std::invalid_argument);
}

// The whole text that a native field reports is one edit within the length limit, with its selection in code points, so undo steps back by what the platform changed alone.
TEST_F(TextEditingTest, TakesTheWholeTextOfANativeFieldAsOneEdit) {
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
TEST_F(TextEditingTest, DeletesTheTextThatTwoCaretsShareOnce) {
    const text::Selection carets({{.anchor = 6, .head = 6}, {.anchor = 8, .head = 8}});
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

// Each family of systems edits with its own keys, and a page takes both without letting the Control bindings of Apple platforms take the shortcuts of the others.
TEST_F(TextEditingTest, BindsTheKeysOfEachSystem) {
    using Binding = TextEditing::Binding;
    const input::KeyModifiers command{.super = true};
    const input::KeyModifiers option{.alt = true};
    const input::KeyModifiers control{.control = true};
    const input::KeyModifiers controlShift{.shift = true, .control = true};

    EXPECT_EQ(TextEditing::findBinding(key(input::Key::Left, command), Keys::Apple), (Binding{.command = Command::MoveRowStart}));
    EXPECT_EQ(TextEditing::findBinding(key(input::Key::Left, option), Keys::Apple), (Binding{.command = Command::MoveWordBackward}));
    EXPECT_EQ(TextEditing::findBinding(key(input::Key::A, control), Keys::Apple), (Binding{.command = Command::MoveLineStart}));
    EXPECT_EQ(TextEditing::findBinding(key(input::Key::Z, {.shift = true, .super = true}), Keys::Apple), (Binding{.command = Command::Redo}));
    EXPECT_FALSE(TextEditing::findBinding(key(input::Key::Left, control), Keys::Apple));

    EXPECT_EQ(TextEditing::findBinding(key(input::Key::Left, controlShift), Keys::Standard), (Binding{.command = Command::MoveWordBackward, .extend = true}));
    EXPECT_EQ(TextEditing::findBinding(key(input::Key::A, control), Keys::Standard), (Binding{.command = Command::SelectAll}));
    EXPECT_EQ(TextEditing::findBinding(key(input::Key::Y, control), Keys::Standard), (Binding{.command = Command::Redo}));
    EXPECT_EQ(TextEditing::findBinding(key(input::Key::Delete, {.shift = true}), Keys::Standard), (Binding{.command = Command::Cut}));
    EXPECT_FALSE(TextEditing::findBinding(key(input::Key::Left, command), Keys::Standard));

    EXPECT_EQ(TextEditing::findBinding(key(input::Key::A, control), Keys::Browser), (Binding{.command = Command::SelectAll}));
    EXPECT_EQ(TextEditing::findBinding(key(input::Key::A, command), Keys::Browser), (Binding{.command = Command::SelectAll}));
    EXPECT_EQ(TextEditing::findBinding(key(input::Key::Left, option), Keys::Browser), (Binding{.command = Command::MoveWordBackward}));
    EXPECT_EQ(TextEditing::findBinding(key(input::Key::Left, control), Keys::Browser), (Binding{.command = Command::MoveWordBackward}));

    EXPECT_FALSE(TextEditing::findBinding(key(input::Key::B), Keys::Standard));
    EXPECT_FALSE(TextEditing::findBinding({.key = input::Key::Left, .down = false}, Keys::Standard));
}

} // namespace haylen::ui
