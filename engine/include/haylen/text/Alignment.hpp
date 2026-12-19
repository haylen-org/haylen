#pragma once

#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::text {

// Horizontal alignment of each line inside a text block. Start and end follow the direction of the paragraph, so start is the left of left-to-right text and the right of right-to-left text, while left and right keep their side. Fill stretches the spaces of every wrapped line to reach both edges, and the last line of a paragraph stays at the start.
enum class Alignment : std::uint8_t {
    Start,
    End,
    Left,
    Center,
    Right,
    Fill,
};

} // namespace haylen::text

namespace haylen::core {

template <> struct EnumNames<haylen::text::Alignment> : EnumTable<haylen::text::Alignment> {
    static constexpr std::array<Entry, 6> kNames{{{"start", Value::Start}, {"end", Value::End}, {"left", Value::Left}, {"center", Value::Center}, {"right", Value::Right}, {"fill", Value::Fill}}};
};

} // namespace haylen::core
