#include "haylen/text/Buffer.hpp"

#include <exception>
#include <format>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace haylen::text {

Buffer::Buffer() : Buffer(Document{}) {}

Buffer::Buffer(Document text, const History::Options& historyOptions) : document(std::move(text)), history(historyOptions) {}

const Document& Buffer::getDocument() const noexcept {
    return document;
}

const Selection& Buffer::getSelection() const noexcept {
    return selection;
}

void Buffer::setSelection(Selection value) {
    requireFit(value);
    selection = std::move(value);
    history.breakGroup();
}

void Buffer::completeSelection(Selection value) {
    requireFit(value);
    selection = std::move(value);
    history.completeLast(selection);
}

void Buffer::requireFit(const Selection& value) const {
    if (!value.fits(document)) {
        throw std::invalid_argument(std::format("A selection must lie inside the text of {} bytes and on the start of characters.", document.size()));
    }
}

History& Buffer::getHistory() noexcept {
    return history;
}

const History& Buffer::getHistory() const noexcept {
    return history;
}

void Buffer::apply(const Transaction& transaction) {
    if (transaction.changes.getLength() != document.size()) {
        throw std::invalid_argument(std::format("The changes of an edit are made for a text of {} bytes, but the text has {} bytes.", transaction.changes.getLength(), document.size()));
    }

    for (const ChangeSet::Change& change : transaction.changes.getChanges()) {
        if (!document.isBoundary(change.from) || !document.isBoundary(change.to)) {
            throw std::invalid_argument(std::format("The change from {} to {} must start and end where characters start.", change.from, change.to));
        }
    }

    Document after = transaction.changes.apply(document);
    if (!transaction.selectionAfter.fits(after)) {
        throw std::invalid_argument(std::format("The selection after an edit must lie inside the edited text of {} bytes and on the start of characters.", after.size()));
    }

    history.add(transaction, document);
    commit(transaction, std::move(after), Source::Edit);
}

void Buffer::replace(std::size_t from, std::size_t to, std::string_view text, Transaction::Kind kind, double time) {
    ChangeSet changes(document.size(), {{.from = from, .to = to, .text = std::string(text)}});
    Selection after = selection.map(changes);
    apply({.changes = std::move(changes), .selectionBefore = selection, .selectionAfter = std::move(after), .kind = kind, .time = time});
}

bool Buffer::undo() {
    const std::optional<Transaction> taken = history.undo(document);
    if (!taken) {
        return false;
    }

    commit(*taken, taken->changes.apply(document), Source::Undo);
    return true;
}

bool Buffer::redo() {
    const std::optional<Transaction> taken = history.redo(document);
    if (!taken) {
        return false;
    }

    commit(*taken, taken->changes.apply(document), Source::Redo);
    return true;
}

void Buffer::reset(Document text) {
    std::vector<ChangeSet::Change> whole;
    whole.push_back({.from = 0, .to = document.size(), .text = text.getText()});
    const Transaction transaction{.changes = ChangeSet(document.size(), std::move(whole)), .selectionBefore = selection, .selectionAfter = Selection::cursor(0)};
    history.clear();
    commit(transaction, std::move(text), Source::Reset);
}

// The document before stays alive for the listeners, which read it to find the lines that the changes touched.
void Buffer::commit(const Transaction& transaction, Document after, Source source) {
    const Document before = std::exchange(document, std::move(after));
    const Document edited = document;
    selection = transaction.selectionAfter;
    announce({.transaction = transaction, .before = before, .after = edited, .source = source});
}

// A listener that fails keeps no other from hearing the changes, since a highlighter that missed one would highlight another text, and the first failure reaches the caller of the first edit.
void Buffer::announce(const Change& change) {
    if (announcing) {
        waiting.push_back({.transaction = change.transaction, .before = change.before, .after = change.after, .source = change.source});
        return;
    }

    std::exception_ptr failure;
    // clang-format off
    const auto tell = [this, &failure](const Change& told) {
        try {
            changed.emitToAll(told);
        } catch (...) {
            failure = failure ? failure : std::current_exception();
        }
    };
    // clang-format on

    announcing = true;
    tell(change);
    while (!waiting.empty()) {
        const Waiting next = std::move(waiting.front());
        waiting.pop_front();
        tell({.transaction = next.transaction, .before = next.before, .after = next.after, .source = next.source});
    }

    announcing = false;
    if (failure) {
        std::rethrow_exception(failure);
    }
}

} // namespace haylen::text
