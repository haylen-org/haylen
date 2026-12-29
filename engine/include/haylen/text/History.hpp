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

// The undo and redo history of a document. Each step of undo takes back a group of edits: typing, deleting or backspacing joins the group before it when it is of the same kind and follows within the pause, an explicit group joins every edit inside it, and every other edit starts a group of its own. The history keeps the newest groups within a number of groups and a bound of memory, whichever it reaches first, so a program that rewrites a long document over and over fills no memory, and it knows whether the document is at the revision that was last saved.
class History final {
  public:
    static constexpr std::size_t kDefaultMemory = std::size_t{8} * 1024U * 1024U;

    struct Options {
        double pause = 0.5;

        // The most groups to undo, and the bytes that they take before the oldest ones leave, while the last group always stays.
        std::size_t limit = 200;
        std::size_t memory = kDefaultMemory;
    };

    History();
    explicit History(const Options& settings);

    // Takes other options, whose bounds the groups keep to at once. Throws `std::invalid_argument` for a pause below zero seconds, a limit of no group and no memory.
    void setOptions(const Options& value);
    [[nodiscard]] const Options& getOptions() const noexcept {
        return options;
    }

    // Records an edit that applied to the document before it. An edit without changes, such as a move of the caret, records nothing and ends the group of typing it follows, except a change of format, which takes a step of undo of its own while its styles live beside the text.
    void add(const Transaction& transaction, const Document& before);

    // Returns the edit that takes back the last group, which applies to the current document, and keeps the group for redo.
    [[nodiscard]] std::optional<Transaction> undo(const Document& current);
    [[nodiscard]] std::optional<Transaction> redo(const Document& current);

    // Joins every edit until the matching end into one group, and lets nested groups join the outermost one. An undo or a redo inside the group ends the step, and the edits after it make another. A group whose edits took each other back, such as a composition that the person cancelled, leaves no step.
    void beginGroup();
    void endGroup();

    // Joins every edit of an input method into one group until the matching end, however long the person takes. A composition that only typed or only deleted, such as a keyboard that composes each letter or the word at the caret, then counts as typing: it joins the step before it by the pause, and the edits after it join it. A composition that rewrote what it composed, such as kana that became a word, stays a step of its own, and one without an edit ends no step.
    void beginComposition();
    void endComposition();

    // Gives the newest step the selection that it left, for an editor that hears where the caret went after the text, and ends no step.
    void completeLast(const Selection& after);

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

    // Counts the bytes that an editor keeps beside the text for the revision that the document is at, such as the styles of rich text, to the memory of the last group, so a long history of a large document stays within its bound with them. Without a group to undo it counts nothing.
    void noteMemory(std::size_t bytes);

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

        // The bytes that the group takes, and those of them that an editor keeps beside the text.
        std::size_t memory = 0;
        std::size_t beside = 0;
    };

    // What the edits of the composition that runs did so far.
    struct Composition {
        // Whether its first edit follows the step before it as typing does.
        bool follows = false;

        // Whether every edit typed or every edit deleted, so none replaced what stood there.
        bool plain = true;
    };

    static void requireOptions(const Options& value);
    [[nodiscard]] static bool isJoinable(Transaction::Kind kind) noexcept;
    [[nodiscard]] static std::size_t measure(const Entry& entry) noexcept;

    // Measures the newest group again, once an edit made it or joined it, and lets the oldest groups go past the bounds of the options.
    void settleLast();
    void dropOldest();
    void startOver() noexcept;
    [[nodiscard]] bool joinsLast(const Transaction& transaction) const noexcept;
    [[nodiscard]] bool followsLast(const Transaction& transaction) const noexcept;
    void noteComposed(const Transaction& transaction) noexcept;

    // Joins the newest group to the one before it.
    void joinNewest();

    Options options;
    std::deque<Entry> undone;
    std::vector<Entry> redone;
    std::size_t memory = 0;
    std::uint64_t nextRevision = 1;
    std::uint64_t baseRevision = 0;
    std::uint64_t savedRevision = 0;
    std::size_t groupDepth = 0;
    std::optional<Composition> composition;
    bool groupStarted = false;
    bool broken = true;
};

} // namespace haylen::text
