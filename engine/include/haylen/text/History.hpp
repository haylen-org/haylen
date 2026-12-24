#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <optional>
#include <vector>

#include "haylen/text/ChangeSet.hpp"
#include "haylen/text/Document.hpp"
#include "haylen/text/Selection.hpp"
#include "haylen/text/Transaction.hpp"

namespace haylen::text {

// The undo and redo history of a document. Each step of undo takes back a group of edits: typing, deleting or backspacing joins the group before it when it is of the same kind and follows within the pause, an explicit group joins every edit inside it, and every other edit starts a group of its own. The history keeps a bounded number of groups and knows whether the document is at the revision that was last saved.
class History final {
  public:
    struct Options {
        double pause = 0.5;
        std::size_t limit = 200;
    };

    History();
    explicit History(const Options& settings);

    // Records an edit that applied to the document before it. An edit without changes, such as a move of the caret, records nothing and ends the group of typing it follows, except a change of format, which takes a step of undo of its own while its styles live beside the text.
    void add(const Transaction& transaction, const Document& before);

    // Returns the edit that takes back the last group, which applies to the current document, and keeps the group for redo.
    [[nodiscard]] std::optional<Transaction> undo(const Document& current);
    [[nodiscard]] std::optional<Transaction> redo(const Document& current);

    // Joins every edit until the matching end into one group, and lets nested groups join the outermost one. An undo or a redo inside the group ends the step, and the edits after it make another. A group whose edits took each other back, such as a composition that the person cancelled, leaves no step.
    void beginGroup();
    void endGroup();

    // Makes the next edit start a group of its own.
    void breakGroup() noexcept;

    [[nodiscard]] bool canUndo() const noexcept;
    [[nodiscard]] bool canRedo() const noexcept;
    [[nodiscard]] std::size_t getUndoCount() const noexcept;
    [[nodiscard]] std::size_t getRedoCount() const noexcept;

    // Marks the current revision as saved, and tells whether the document is at the saved revision, which undo and redo reach again.
    void markSaved() noexcept;
    [[nodiscard]] bool isSaved() const noexcept;

    // The revision that the document is at, which every recorded edit makes anew and undo and redo reach again, and whether undo or redo can still reach a revision, so what an editor keeps beside the text for each revision, such as the styles of rich text, follows the steps of undo.
    [[nodiscard]] std::uint64_t getRevision() const noexcept;
    [[nodiscard]] bool hasRevision(std::uint64_t revision) const noexcept;

    // Forgets every step. A group that is open stays open until its end, whose edits from here on make a step of their own.
    void clear() noexcept;

  private:
    // A group of edits as the changes that take it back, which apply to the document after it, with the selections around it and the revision it leads to.
    struct Entry {
        ChangeSet changes;
        Selection selectionBefore;
        Selection selectionAfter;
        Transaction::Kind kind = Transaction::Kind::Command;
        double time = 0.0;
        std::uint64_t revision = 0;
    };

    void startOver() noexcept;
    [[nodiscard]] bool joinsLast(const Transaction& transaction) const noexcept;

    Options options;
    std::deque<Entry> undone;
    std::vector<Entry> redone;
    std::uint64_t nextRevision = 1;
    std::uint64_t baseRevision = 0;
    std::uint64_t savedRevision = 0;
    std::size_t groupDepth = 0;
    bool groupStarted = false;
    bool broken = true;
};

} // namespace haylen::text
