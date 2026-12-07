#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

#include "haylen/core/EnumNames.hpp"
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
        Source source = Source::Edit;
    };

    Buffer();
    explicit Buffer(Document text, const History::Options& historyOptions = {});

    [[nodiscard]] const Document& getDocument() const noexcept;
    [[nodiscard]] const Selection& getSelection() const noexcept;

    // Moves the selection without changing the text, which ends the group of typing that the history keeps.
    void setSelection(Selection value);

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

    // Emits after every change of the text, once the buffer holds the new document and selection.
    core::Signal<const Change&> changed;

  private:
    void commit(const Transaction& transaction, Document after, Source source);

    Document document;
    Selection selection;
    History history;
};

} // namespace haylen::text

namespace haylen::core {

template <> struct EnumNames<haylen::text::Buffer::Source> {
    using Value = haylen::text::Buffer::Source;

    static constexpr std::array<std::pair<std::string_view, Value>, 4> kNames{{{"edit", Value::Edit}, {"undo", Value::Undo}, {"redo", Value::Redo}, {"reset", Value::Reset}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

} // namespace haylen::core
