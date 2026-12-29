#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::procedural2d {

// A side of a cell of a map, where `y` grows downward.
enum class Side2D : std::uint8_t {
    Right,
    Down,
    Left,
    Up,
};

} // namespace haylen::procedural2d

namespace haylen::core {

template <> struct EnumNames<haylen::procedural2d::Side2D> : EnumTable<haylen::procedural2d::Side2D> {
    static constexpr std::array<Entry, 4> kNames{{{"right", Value::Right}, {"down", Value::Down}, {"left", Value::Left}, {"up", Value::Up}}};
};

} // namespace haylen::core
