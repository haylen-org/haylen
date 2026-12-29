#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <optional>
#include <string_view>
#include <utility>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/text/Document.hpp"
#include "haylen/text/History.hpp"
#include "haylen/text/Selection.hpp"
#include "haylen/text/Transaction.hpp"

namespace haylen::text {

// The text that an editor works on: a document, its selection and its undo history, which every edit goes through as a transaction, with a signal that tells what each edit changed, so views, highlighters and the platform keep up with it.
class Buffer final {
  public:
    // What made a change: an edit, an undo, a redo, or a reset that replaced the whole text.
    enum class Source : std::uint8_t {
        Edit,
        Undo,
        Redo,
        Reset,
    };

    struct Change {
        const Transaction& transaction;
        const Document& before;
        const Document& after;
        Source source = Source::Edit;
    };

    Buffer();
    explicit Buffer(Document text, const History::Options& historyOptions = {});

    [[nodiscard]] const Document& getDocument() const noexcept;
    [[nodiscard]] const Selection& getSelection() const noexcept;

    // Moves the selection without changing the text, which ends the group of typing that the history keeps.
    void setSelection(Selection value);

    // Puts the selection where the last edit left it, for an editor that hears of the caret after the text. It ends no group, and a redo of the edit brings this selection back.
    void completeSelection(Selection value);

    [[nodiscard]] History& getHistory() noexcept;
    [[nodiscard]] const History& getHistory() const noexcept;

    // Applies an edit whose changes fit the document and whose selection after it fits the result, and records it in the history.
    void apply(const Transaction& transaction);

    // Replaces a range with the text, mapping the selection through the change.
    void replace(std::size_t from, std::size_t to, std::string_view text, Transaction::Kind kind = Transaction::Kind::Command, double time = 0.0);

    // Takes back the last group of edits, or does again the last one taken back, and tells whether there was one.
    bool undo();
    bool redo();

    // Replaces the whole text and forgets the history, as loading a file does, with the caret at the start.
    void reset(Document text);

    // Emits after every change of the text, once the buffer holds the new document and selection. A listener may edit the buffer, and every listener hears that change after the one that it hears now, so all of them hear the changes in the order they were made.
    core::Signal<const Change&> changed;

  private:
    // A change that a listener made, which waits until every listener heard the change before it.
    struct Waiting {
        Transaction transaction;
        Document before;
        Document after;
        Source source = Source::Edit;
    };

    void requireFit(const Selection& value) const;
    void commit(const Transaction& transaction, Document after, Source source);
    void announce(const Change& change);

    Document document;
    Selection selection;
    History history;
    std::deque<Waiting> waiting;
    bool announcing = false;
};

} // namespace haylen::text

namespace haylen::core {

template <> struct EnumNames<haylen::text::Buffer::Source> : EnumTable<haylen::text::Buffer::Source> {
    static constexpr std::array<Entry, 4> kNames{{{"edit", Value::Edit}, {"undo", Value::Undo}, {"redo", Value::Redo}, {"reset", Value::Reset}}};
};

} // namespace haylen::core
