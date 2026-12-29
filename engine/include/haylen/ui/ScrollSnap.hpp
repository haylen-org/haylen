#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::ui {

// Where the content of a scroll or a collection lands once the person lets go: nowhere but where its motion ends, on the start of an item, with an item in the center of the view or on whole views.
enum class ScrollSnap : std::uint8_t {
    None,
    Item,
    Center,
    Page,
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<haylen::ui::ScrollSnap> : EnumTable<haylen::ui::ScrollSnap> {
    static constexpr std::array<Entry, 4> kNames{{{"none", Value::None}, {"item", Value::Item}, {"center", Value::Center}, {"page", Value::Page}}};
};

} // namespace haylen::core
