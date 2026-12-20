#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>
#include <vector>

namespace haylen::ui {

// The undo and redo history of the edits of a tool, such as the inspector. An edit applies when it is pushed, and an edit that continues the one before it, such as each step of a drag of a slider, merges into it, so one undo takes back the whole gesture. The stack keeps a bounded number of edits and drops the oldest.
class UndoStack final {
  public:
    // An edit that applies and takes itself back. Edits with the same merge key that follow each other merge until the stack breaks the merge, and a key of 0 never merges.
    class Edit {
      public:
        virtual ~Edit() = default;

        virtual void apply() = 0;
        virtual void revert() = 0;

        [[nodiscard]] virtual std::uint64_t getMergeKey() const noexcept {
            return 0;
        }

        // Takes in the later edit, which already applied, so this edit leads to where the later one led, and returns whether it could.
        [[nodiscard]] virtual bool merge(const Edit& later) {
            static_cast<void>(later);
            return false;
        }
    };

    static constexpr std::size_t kDefaultLimit = 200;

    UndoStack() = default;
    explicit UndoStack(std::size_t limit) noexcept;

    // Applies an edit and records it, merging it into the last edit when it continues it, and forgets every edit that undo took back.
    void push(std::unique_ptr<Edit> edit);

    // Makes the next edit start an entry of its own, such as when the finger that drags a slider lifts.
    void breakMerge() noexcept;

    // Take back the last edit or apply again the last edit that undo took back, and return whether there was one.
    bool undo();
    bool redo();

    [[nodiscard]] bool canUndo() const noexcept {
        return !done.empty();
    }
    [[nodiscard]] bool canRedo() const noexcept {
        return !undone.empty();
    }
    [[nodiscard]] std::size_t getUndoCount() const noexcept {
        return done.size();
    }
    [[nodiscard]] std::size_t getRedoCount() const noexcept {
        return undone.size();
    }

    void clear() noexcept;

  private:
    std::deque<std::unique_ptr<Edit>> done;
    std::vector<std::unique_ptr<Edit>> undone;
    std::size_t maximum = kDefaultLimit;
    bool merging = false;
};

} // namespace haylen::ui
