#include <gtest/gtest.h>

#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/core/ScopedConnection.hpp"
#include "haylen/text/Buffer.hpp"

namespace haylen::text {

class BufferTest : public ::testing::Test {
  protected:
    // Types the text at the caret as one edit of typing at the time.
    void type(std::string_view text, double time) {
        const std::size_t caret = buffer.getSelection().getMain().head;
        buffer.replace(caret, caret, text, Transaction::Kind::Typing, time);
    }

    Buffer buffer{Document("hello"), {.pause = 0.5, .limit = 3}};
};

// Typing within the pause joins one undo step, which takes the text and the caret back together.
TEST_F(BufferTest, JoinsTypingWithinThePause) {
    buffer.setSelection(Selection::cursor(5));
    type(" w", 1.0);
    type("or", 1.2);
    type("ld", 1.4);
    type("!", 3.0);
    EXPECT_EQ(buffer.getDocument().getText(), "hello world!");
    EXPECT_EQ(buffer.getHistory().getUndoCount(), 2U);

    ASSERT_TRUE(buffer.undo());
    EXPECT_EQ(buffer.getDocument().getText(), "hello world");
    ASSERT_TRUE(buffer.undo());
    EXPECT_EQ(buffer.getDocument().getText(), "hello");
    EXPECT_EQ(buffer.getSelection().getMain().head, 5U);
    EXPECT_FALSE(buffer.undo());

    ASSERT_TRUE(buffer.redo());
    EXPECT_EQ(buffer.getDocument().getText(), "hello world");
    EXPECT_EQ(buffer.getSelection().getMain().head, 11U);
}

// A move of the caret, another kind of edit and an explicit group each decide where a step ends.
TEST_F(BufferTest, EndsStepsAtMovesKindsAndGroups) {
    buffer.setSelection(Selection::cursor(5));
    type("a", 1.0);
    buffer.setSelection(Selection::cursor(0));
    type("b", 1.1);
    buffer.replace(0, 1, "", Transaction::Kind::Deleting, 1.2);
    EXPECT_EQ(buffer.getHistory().getUndoCount(), 3U);

    buffer.getHistory().beginGroup();
    buffer.replace(0, 0, "x", Transaction::Kind::Command, 2.0);
    buffer.replace(6, 6, "y", Transaction::Kind::Pasting, 9.0);
    buffer.getHistory().endGroup();
    EXPECT_EQ(buffer.getDocument().getText(), "xhelloya");
    ASSERT_TRUE(buffer.undo());
    EXPECT_EQ(buffer.getDocument().getText(), "helloa");
    EXPECT_THROW(buffer.getHistory().endGroup(), std::logic_error);
}

// A composition that only typed joins the typing around it by the pauses, one that wrote nothing ends no step, and one that replaced what it composed stays a step of its own, however long either took.
TEST_F(BufferTest, CountsACompositionThatOnlyTypedAsTyping) {
    History& history = buffer.getHistory();
    buffer.setSelection(Selection::cursor(5));
    type("a", 1.0);
    history.beginComposition();
    history.endComposition();
    history.beginComposition();
    type("b", 1.2);
    type("c", 9.0);
    history.endComposition();
    type("d", 9.1);
    EXPECT_EQ(history.getUndoCount(), 1U);

    history.beginComposition();
    type("k", 9.2);
    buffer.replace(9, 10, "ka", Transaction::Kind::Typing, 9.3);
    history.endComposition();
    type("e", 9.4);
    EXPECT_EQ(buffer.getDocument().getText(), "helloabcdkae");
    EXPECT_EQ(history.getUndoCount(), 3U);

    ASSERT_TRUE(buffer.undo());
    ASSERT_TRUE(buffer.undo());
    EXPECT_EQ(buffer.getDocument().getText(), "helloabcd");
    ASSERT_TRUE(buffer.undo());
    EXPECT_EQ(buffer.getDocument().getText(), "hello");
    ASSERT_TRUE(buffer.redo());
    EXPECT_EQ(buffer.getDocument().getText(), "helloabcd");
    EXPECT_THROW(history.endComposition(), std::logic_error);
}

// An undo inside a group takes back what the group did so far, so the edits after it make a step of their own and never join the step before the group. A text that is replaced inside a group leaves the group open for its end.
TEST_F(BufferTest, KeepsTheStepBeforeAGroupThatUndoes) {
    buffer.replace(5, 5, "!");
    buffer.getHistory().beginGroup();
    buffer.replace(0, 0, "a");
    ASSERT_TRUE(buffer.undo());
    buffer.replace(0, 0, "b");
    buffer.replace(0, 0, "c");
    buffer.getHistory().endGroup();
    ASSERT_TRUE(buffer.undo());
    EXPECT_EQ(buffer.getDocument().getText(), "hello!");

    buffer.getHistory().beginGroup();
    buffer.reset(Document("new"));
    buffer.replace(0, 0, "a");
    buffer.replace(0, 0, "b");
    EXPECT_NO_THROW(buffer.getHistory().endGroup());
    ASSERT_TRUE(buffer.undo());
    EXPECT_EQ(buffer.getDocument().getText(), "new");
}

// The oldest steps leave once there are more than the limit or they fill the memory, whichever comes first, and the last one always stays.
TEST_F(BufferTest, KeepsTheNewestStepsWithinItsLimitAndItsMemory) {
    for (int step = 0; step < 5; ++step) {
        type("a", static_cast<double>(step));
    }

    EXPECT_EQ(buffer.getHistory().getUndoCount(), 3U);

    Buffer small{Document(), {.memory = 10000}};
    for (int step = 0; step < 10; ++step) {
        small.replace(0, small.getDocument().size(), std::string(4000, static_cast<char>('a' + step)));
    }

    EXPECT_EQ(small.getHistory().getUndoCount(), 2U);
    small.replace(0, small.getDocument().size(), std::string(50000, 'z'));
    small.replace(0, small.getDocument().size(), "end");
    EXPECT_EQ(small.getHistory().getUndoCount(), 1U);
    ASSERT_TRUE(small.undo());
    EXPECT_EQ(small.getDocument().size(), 50000U);

    // What an editor keeps beside the text for each step counts too, and the steps that left are no revisions anymore.
    Buffer styled{Document(), {.memory = 10000}};
    const std::uint64_t first = styled.getHistory().getRevision();
    for (int step = 0; step < 10; ++step) {
        styled.replace(0, 0, "a");
        styled.getHistory().noteMemory(4000);
    }

    EXPECT_EQ(styled.getHistory().getUndoCount(), 2U);
    EXPECT_FALSE(styled.getHistory().hasRevision(first));
    EXPECT_TRUE(styled.getHistory().hasRevision(styled.getHistory().getRevision()));
}

// The saved revision comes back through undo and redo.
TEST_F(BufferTest, ReachesTheSavedRevisionAgain) {
    buffer.replace(0, 0, "a");
    buffer.getHistory().markSaved();
    EXPECT_TRUE(buffer.getHistory().isSaved());
    ASSERT_TRUE(buffer.undo());
    EXPECT_FALSE(buffer.getHistory().isSaved());
    ASSERT_TRUE(buffer.redo());
    EXPECT_TRUE(buffer.getHistory().isSaved());
    buffer.replace(0, 0, "z");
    EXPECT_FALSE(buffer.getHistory().isSaved());
    EXPECT_FALSE(buffer.getHistory().canRedo());
}

// A change of format takes a step of undo without text, and every revision that undo or redo reaches stays known until a new edit drops the steps of redo.
TEST_F(BufferTest, StepsThroughFormatsByRevision) {
    const std::uint64_t start = buffer.getHistory().getRevision();
    buffer.apply({.changes = ChangeSet(5, {}), .selectionBefore = {}, .selectionAfter = {}, .kind = Transaction::Kind::Format});
    const std::uint64_t formatted = buffer.getHistory().getRevision();
    EXPECT_NE(formatted, start);
    EXPECT_EQ(buffer.getHistory().getUndoCount(), 1U);

    ASSERT_TRUE(buffer.undo());
    EXPECT_EQ(buffer.getHistory().getRevision(), start);
    EXPECT_EQ(buffer.getDocument().getText(), "hello");
    EXPECT_TRUE(buffer.getHistory().hasRevision(formatted));

    buffer.replace(0, 0, "a");
    EXPECT_FALSE(buffer.getHistory().hasRevision(formatted));
    EXPECT_TRUE(buffer.getHistory().hasRevision(start));
}

TEST_F(BufferTest, TellsListenersWhatEachChangeDid) {
    std::vector<std::string> heard;
    const core::ScopedConnection connection(buffer.changed.connect([&heard](const Buffer::Change& change) { heard.push_back(change.before.getText() + ">" + std::to_string(static_cast<int>(change.source))); }));
    buffer.replace(0, 5, "bye");
    static_cast<void>(buffer.undo());
    static_cast<void>(buffer.redo());
    buffer.reset(Document("new"));
    EXPECT_EQ(heard, (std::vector<std::string>{"hello>0", "bye>1", "hello>2", "bye>3"}));
    EXPECT_FALSE(buffer.getHistory().canUndo());
    EXPECT_EQ(buffer.getSelection().getMain().head, 0U);
}

// An editor that closes brackets edits the text from its listener, and the listeners after it hear both edits in the order they were made, each with the text that it left, also when one of them fails.
TEST_F(BufferTest, TellsEveryListenerTheEditsOfAListenerInOrder) {
    // clang-format off
    const core::ScopedConnection closing(buffer.changed.connect([this](const Buffer::Change& change) {
        if (change.transaction.changes.getChanges().front().text == "(") {
            buffer.replace(6, 6, ")");
            throw std::runtime_error("The editor failed.");
        }
    }));
    // clang-format on
    std::vector<std::string> heard;
    const core::ScopedConnection connection(buffer.changed.connect([&heard](const Buffer::Change& change) { heard.push_back(change.before.getText() + ">" + change.after.getText()); }));
    EXPECT_THROW(buffer.replace(5, 5, "("), std::runtime_error);
    EXPECT_EQ(heard, (std::vector<std::string>{"hello>hello(", "hello(>hello()"}));

    buffer.replace(0, 0, "_");
    EXPECT_EQ(heard.back(), "hello()>_hello()");
}

TEST_F(BufferTest, RefusesEditsThatDoNotFit) {
    EXPECT_THROW(buffer.apply({.changes = ChangeSet(3, {}), .selectionBefore = {}, .selectionAfter = {}}), std::invalid_argument);
    EXPECT_THROW(buffer.apply({.changes = ChangeSet(5, {{.from = 0, .to = 0, .text = "x"}}), .selectionBefore = {}, .selectionAfter = Selection::cursor(9)}), std::invalid_argument);
    EXPECT_THROW(buffer.setSelection(Selection::cursor(6)), std::invalid_argument);
    EXPECT_EQ(buffer.getDocument().getText(), "hello");
}

} // namespace haylen::text
