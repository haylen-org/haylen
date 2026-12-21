#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

#include "haylen/core/EnumTable.hpp"
#include "haylen/text/ChangeSet.hpp"
#include "haylen/text/Selection.hpp"

namespace haylen::text {

// One edit of a document: its changes, the selection before and after them, the kind of edit, which decides how the undo history joins it with the edits around it, and the time it happened, in seconds of any clock that only moves forward. A change of format, such as bold over a selection of rich text, changes no text and still takes a step of undo.
struct Transaction {
    enum class Kind : std::uint8_t {
        Typing,
        Deleting,
        Backspacing,
        Pasting,
        Command,
        Format,
    };

    ChangeSet changes;
    Selection selectionBefore;
    Selection selectionAfter;
    Kind kind = Kind::Command;
    double time = 0.0;
};

} // namespace haylen::text

namespace haylen::core {

template <> struct EnumNames<haylen::text::Transaction::Kind> : EnumTable<haylen::text::Transaction::Kind> {
    static constexpr std::array<Entry, 6> kNames{{{"typing", Value::Typing}, {"deleting", Value::Deleting}, {"backspacing", Value::Backspacing}, {"pasting", Value::Pasting}, {"command", Value::Command}, {"format", Value::Format}}};
};

} // namespace haylen::core
