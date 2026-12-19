#pragma once

#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::ui {

// Whether the focus wraps around to the other side of a node when a move would leave it, across its width, its height or both.
enum class FocusWrap : std::uint8_t {
    None,
    Horizontal,
    Vertical,
    Both,
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<ui::FocusWrap> : EnumTable<ui::FocusWrap> {
    static constexpr std::array<Entry, 4> kNames{{{"none", Value::None}, {"horizontal", Value::Horizontal}, {"vertical", Value::Vertical}, {"both", Value::Both}}};
};

} // namespace haylen::core
