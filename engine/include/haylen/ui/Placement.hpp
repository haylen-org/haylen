#pragma once

#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::ui {

// Where a GUI lays out its root: inside the safe area, over the whole visible screen, or inside the area of a node of another GUI, such as the middle between the bars of an app.
enum class Placement : std::uint8_t {
    Safe,
    Screen,
    Region,
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<ui::Placement> : EnumTable<ui::Placement> {
    static constexpr std::array<Entry, 3> kNames{{{"safe", Value::Safe}, {"screen", Value::Screen}, {"region", Value::Region}}};
};

} // namespace haylen::core
