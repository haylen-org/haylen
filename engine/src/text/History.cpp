#include "haylen/text/History.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace haylen::text {

History::History() : History(Options{}) {}

History::History(const Options& settings) : options(settings) {
    if (!(options.pause >= 0.0) || options.limit == 0) {
        throw std::invalid_argument("An undo history needs a pause of zero seconds or more and a limit of one group or more.");
    }
}

// The inverse of the edit composed before the changes of the group takes the document after the edit back to the document before the group.
void History::add(const Transaction& transaction, const Document& before) {
    if (transaction.changes.empty() && transaction.kind != Transaction::Kind::Format) {
        breakGroup();
        return;
    }

    redone.clear();
    ChangeSet inverse = transaction.changes.invert(before);
    if (joinsLast(transaction)) {
        Entry& last = undone.back();
        last.changes = inverse.compose(last.changes);
        last.selectionAfter = transaction.selectionAfter;
        last.time = transaction.time;
        last.revision = nextRevision++;
        return;
    }

    undone.push_back({.changes = std::move(inverse), .selectionBefore = transaction.selectionBefore, .selectionAfter = transaction.selectionAfter, .kind = transaction.kind, .time = transaction.time, .revision = nextRevision++});
    groupStarted = groupDepth > 0;
    broken = false;
    while (undone.size() > options.limit) {
        baseRevision = undone.front().revision;
        undone.pop_front();
    }
}

std::optional<Transaction> History::undo(const Document& current) {
    if (undone.empty()) {
        return std::nullopt;
    }

    Entry entry = std::move(undone.back());
    undone.pop_back();
    Transaction taken{.changes = entry.changes, .selectionBefore = entry.selectionAfter, .selectionAfter = entry.selectionBefore, .kind = Transaction::Kind::Command, .time = entry.time};
    entry.changes = entry.changes.invert(current);
    redone.push_back(std::move(entry));
    startOver();
    return taken;
}

std::optional<Transaction> History::redo(const Document& current) {
    if (redone.empty()) {
        return std::nullopt;
    }

    Entry entry = std::move(redone.back());
    redone.pop_back();
    Transaction taken{.changes = entry.changes, .selectionBefore = entry.selectionBefore, .selectionAfter = entry.selectionAfter, .kind = Transaction::Kind::Command, .time = entry.time};
    entry.changes = entry.changes.invert(current);
    undone.push_back(std::move(entry));
    startOver();
    return taken;
}

void History::beginGroup() {
    if (groupDepth == 0) {
        groupStarted = false;
    }

    ++groupDepth;
}

void History::endGroup() {
    if (groupDepth == 0) {
        throw std::logic_error("The \"endGroup\" call has no matching \"beginGroup\".");
    }

    --groupDepth;
    if (groupDepth > 0) {
        return;
    }

    if (groupStarted && !undone.empty() && undone.back().kind != Transaction::Kind::Format && undone.back().changes.empty()) {
        undone.pop_back();
    }

    breakGroup();
}

void History::breakGroup() noexcept {
    broken = true;
    if (groupDepth == 0) {
        groupStarted = false;
    }
}

// The step that an open group made is not the last one anymore, so the next edit of the group makes another.
void History::startOver() noexcept {
    broken = true;
    groupStarted = false;
}

bool History::canUndo() const noexcept {
    return !undone.empty();
}

bool History::canRedo() const noexcept {
    return !redone.empty();
}

std::size_t History::getUndoCount() const noexcept {
    return undone.size();
}

std::size_t History::getRedoCount() const noexcept {
    return redone.size();
}

void History::markSaved() noexcept {
    savedRevision = getRevision();
}

bool History::isSaved() const noexcept {
    return savedRevision == getRevision();
}

void History::clear() noexcept {
    undone.clear();
    redone.clear();
    baseRevision = nextRevision++;
    savedRevision = baseRevision;
    startOver();
}

bool History::joinsLast(const Transaction& transaction) const noexcept {
    if (undone.empty()) {
        return false;
    }

    if (groupDepth > 0) {
        return groupStarted;
    }

    const Entry& last = undone.back();
    const bool joinable = transaction.kind == Transaction::Kind::Typing || transaction.kind == Transaction::Kind::Deleting || transaction.kind == Transaction::Kind::Backspacing;
    return !broken && joinable && transaction.kind == last.kind && transaction.time - last.time <= options.pause;
}

std::uint64_t History::getRevision() const noexcept {
    return undone.empty() ? baseRevision : undone.back().revision;
}

bool History::hasRevision(std::uint64_t revision) const noexcept {
    const auto reaches = [revision](const Entry& entry) { return entry.revision == revision; };
    return revision == baseRevision || std::ranges::any_of(undone, reaches) || std::ranges::any_of(redone, reaches);
}

} // namespace haylen::text
