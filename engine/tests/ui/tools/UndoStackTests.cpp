#include <gtest/gtest.h>

#include <cstdint>
#include <memory>

#include "ui/tools/UndoStack.hpp"

namespace haylen::ui {

// Records the edits of a tool so undo takes back a whole gesture and redo applies it again.
class UndoStackTest : public ::testing::Test {
  protected:
    // Sets a number from one value to another, and merges the later settings of the same key.
    class SetNumber final : public UndoStack::Edit {
      public:
        SetNumber(int& subject, int value, std::uint64_t key) : target(subject), before(subject), after(value), mergeKey(key) {}

        void apply() override {
            target = after;
        }
        void revert() override {
            target = before;
        }
        [[nodiscard]] std::uint64_t getMergeKey() const noexcept override {
            return mergeKey;
        }
        [[nodiscard]] bool merge(const UndoStack::Edit& later) override {
            after = static_cast<const SetNumber&>(later).after;
            return true;
        }

      private:
        int& target;
        int before;
        int after;
        std::uint64_t mergeKey;
    };

    void set(int value, std::uint64_t key = 0) {
        stack.push(std::make_unique<SetNumber>(number, value, key));
    }

    UndoStack stack;
    int number = 0;
};

TEST_F(UndoStackTest, TakesBackAndAppliesAgainEachEdit) {
    set(1);
    set(2);
    EXPECT_EQ(number, 2);

    EXPECT_TRUE(stack.undo());
    EXPECT_EQ(number, 1);
    EXPECT_TRUE(stack.undo());
    EXPECT_EQ(number, 0);
    EXPECT_FALSE(stack.undo());

    EXPECT_TRUE(stack.redo());
    EXPECT_EQ(number, 1);
    EXPECT_EQ(stack.getUndoCount(), 1U);
    EXPECT_EQ(stack.getRedoCount(), 1U);
}

// The steps of one drag merge into one edit until the drag ends, and a new edit forgets what undo took back.
TEST_F(UndoStackTest, MergesTheStepsOfAGestureUntilTheMergeBreaks) {
    set(1, 7);
    set(2, 7);
    set(3, 7);
    EXPECT_EQ(stack.getUndoCount(), 1U);

    stack.breakMerge();
    set(4, 7);
    EXPECT_EQ(stack.getUndoCount(), 2U);

    stack.undo();
    EXPECT_EQ(number, 3);
    stack.undo();
    EXPECT_EQ(number, 0);

    stack.redo();
    set(9, 8);
    EXPECT_EQ(number, 9);
    EXPECT_FALSE(stack.canRedo());
    EXPECT_EQ(stack.getUndoCount(), 2U);
}

// An edit after an undo never merges into the edit that undo uncovered, and other keys never merge.
TEST_F(UndoStackTest, StartsANewEntryAfterAnUndoAndForOtherKeys) {
    set(1, 7);
    set(2, 8);
    EXPECT_EQ(stack.getUndoCount(), 2U);

    stack.undo();
    set(5, 7);
    EXPECT_EQ(stack.getUndoCount(), 2U);
    stack.undo();
    EXPECT_EQ(number, 1);
}

TEST_F(UndoStackTest, DropsTheOldestEditsPastItsLimit) {
    UndoStack small(2);
    int value = 0;
    for (int step = 1; step <= 3; ++step) {
        small.push(std::make_unique<SetNumber>(value, step, 0));
    }

    EXPECT_EQ(small.getUndoCount(), 2U);
    small.undo();
    small.undo();
    EXPECT_EQ(value, 1);
    EXPECT_FALSE(small.undo());
}

} // namespace haylen::ui
