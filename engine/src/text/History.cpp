#include "haylen/text/History.hpp"

#include <algorithm>
#include <functional>
#include <stdexcept>
#include <utility>

namespace haylen::text {

History::History() : History(Options{}) {}

History::History(const Options& settings) : options(settings) {
    requireOptions(options);
}

void History::requireOptions(const Options& value) {
    if (!(value.pause >= 0.0) || value.limit == 0 || value.memory == 0) {
        throw std::invalid_argument("An undo history needs a \"pause\" of zero seconds or more, a \"limit\" of one step or more and a \"memory\" of one byte or more.");
    }
}

void History::setOptions(const Options& value) {
    requireOptions(value);
    options = value;
    dropOldest();
}

std::size_t History::measure(const Entry& entry) noexcept {
    std::size_t bytes = sizeof(Entry) + entry.beside + (entry.selectionBefore.getRanges().size() + entry.selectionAfter.getRanges().size()) * sizeof(Selection::Range);
    for (const ChangeSet::Change& change : entry.changes.getChanges()) {
        bytes += sizeof(ChangeSet::Change) + change.text.size();
    }

    return bytes;
}

void History::settleLast() {
    Entry& last = undone.back();
    memory -= last.memory;
    last.memory = measure(last);
    memory += last.memory;
    dropOldest();
}

void History::dropOldest() {
    while (undone.size() > options.limit || (memory > options.memory && undone.size() > 1)) {
        baseRevision = undone.front().revision;
        memory -= undone.front().memory;
        undone.pop_front();
    }
}

// The inverse of the edit composed before the changes of the group takes the document after the edit back to the document before the group.
void History::add(const Transaction& transaction, const Document& before) {
    if (transaction.changes.empty() && transaction.kind != Transaction::Kind::Format) {
        breakGroup();
        return;
    }

    if (composition) {
        noteComposed(transaction);
    }

    redone.clear();
    ChangeSet inverse = transaction.changes.invert(before);
    if (joinsLast(transaction)) {
        Entry& last = undone.back();
        last.changes = inverse.compose(last.changes);
        last.selectionAfter = transaction.selectionAfter;
        last.time = transaction.time;
        last.revision = nextRevision++;
        settleLast();
        return;
    }

    undone.push_back({.changes = std::move(inverse), .selectionBefore = transaction.selectionBefore, .selectionAfter = transaction.selectionAfter, .kind = transaction.kind, .time = transaction.time, .revision = nextRevision++});
    groupStarted = groupDepth > 0;
    broken = false;
    settleLast();
}

std::optional<Transaction> History::undo(const Document& current) {
    if (undone.empty()) {
        return std::nullopt;
    }

    Entry entry = std::move(undone.back());
    undone.pop_back();
    memory -= entry.memory;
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
    entry.memory = 0;
    undone.push_back(std::move(entry));
    settleLast();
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
        memory -= undone.back().memory;
        undone.pop_back();
    }

    breakGroup();
}

void History::beginComposition() {
    if (groupDepth == 0) {
        composition = Composition{};
    }

    beginGroup();
}

// A composition inside a group belongs to the step of the group.
void History::endComposition() {
    if (groupDepth == 0) {
        throw std::logic_error("The \"endComposition\" call has no matching \"beginComposition\".");
    }

    const Composition ended = groupDepth == 1 && composition ? *std::exchange(composition, std::nullopt) : Composition{.plain = false};
    if (!ended.plain) {
        endGroup();
        return;
    }

    --groupDepth;
    if (std::exchange(groupStarted, false) && ended.follows && undone.size() > 1) {
        joinNewest();
    }
}

void History::noteComposed(const Transaction& transaction) noexcept {
    const bool first = !groupStarted;
    if (first) {
        composition->follows = followsLast(transaction);
    }

    const bool replaces = std::ranges::any_of(transaction.changes.getChanges(), [](const ChangeSet::Change& change) { return change.from != change.to && !change.text.empty(); });
    const bool alike = first || transaction.kind == undone.back().kind;
    composition->plain = composition->plain && !replaces && alike && isJoinable(transaction.kind);
}

// The changes of a group take back the edits of the ones after it first, and the selection, the time and the revision are those that the newest one left.
void History::joinNewest() {
    Entry newest = std::move(undone.back());
    undone.pop_back();
    memory -= newest.memory;
    Entry& last = undone.back();
    last.changes = newest.changes.compose(last.changes);
    last.selectionAfter = std::move(newest.selectionAfter);
    last.time = newest.time;
    last.revision = newest.revision;
    last.beside = newest.beside;
    settleLast();
}

void History::completeLast(const Selection& after) {
    if (undone.empty()) {
        return;
    }

    undone.back().selectionAfter = after;
    settleLast();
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
    memory = 0;
    baseRevision = nextRevision++;
    savedRevision = baseRevision;
    startOver();
}

bool History::joinsLast(const Transaction& transaction) const noexcept {
    if (undone.empty()) {
        return false;
    }

    return groupDepth > 0 ? groupStarted : followsLast(transaction);
}

bool History::followsLast(const Transaction& transaction) const noexcept {
    return !broken && !undone.empty() && isJoinable(transaction.kind) && transaction.kind == undone.back().kind && transaction.time - undone.back().time <= options.pause;
}

bool History::isJoinable(Transaction::Kind kind) noexcept {
    return kind == Transaction::Kind::Typing || kind == Transaction::Kind::Deleting || kind == Transaction::Kind::Backspacing;
}

std::uint64_t History::getRevision() const noexcept {
    return undone.empty() ? baseRevision : undone.back().revision;
}

// Every edit makes a higher revision than the ones before it, so the groups to undo stand in the order of their revisions and the groups to redo against it.
bool History::hasRevision(std::uint64_t revision) const noexcept {
    return revision == baseRevision || std::ranges::binary_search(undone, revision, {}, &Entry::revision) || std::ranges::binary_search(redone, revision, std::ranges::greater{}, &Entry::revision);
}

void History::noteMemory(std::size_t bytes) {
    if (undone.empty()) {
        return;
    }

    undone.back().beside = bytes;
    settleLast();
}

} // namespace haylen::text
