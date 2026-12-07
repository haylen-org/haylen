#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

#include "haylen/core/EnumNames.hpp"
#include "haylen/text/ChangeSet.hpp"
#include "haylen/text/Selection.hpp"

namespace haylen::text {

// One edit of a document: its changes, the selection before and after them, the kind of edit, which decides how the undo history joins it with the edits around it, and the time it happened, in seconds of any clock that only moves forward.
struct Transaction {
    enum class Kind : std::uint8_t {
        Typing,
        Deleting,
        Backspacing,
        Pasting,
        Command,
    };

    ChangeSet changes;
    Selection selectionBefore;
    Selection selectionAfter;
    Kind kind = Kind::Command;
    double time = 0.0;
};

} // namespace haylen::text

namespace haylen::core {

template <> struct EnumNames<haylen::text::Transaction::Kind> {
    using Value = haylen::text::Transaction::Kind;

    static constexpr std::array<std::pair<std::string_view, Value>, 5> kNames{{{"typing", Value::Typing}, {"deleting", Value::Deleting}, {"backspacing", Value::Backspacing}, {"pasting", Value::Pasting}, {"command", Value::Command}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

} // namespace haylen::core
