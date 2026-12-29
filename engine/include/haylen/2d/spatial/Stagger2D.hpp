#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::spatial2d {

// How the cells of staggered and hexagonal grids shift, in the words of the map properties of Tiled.
struct Stagger2D {
    // The axis that the shifted lines of cells count along: `X` shifts every other column down and `Y` every other row to the right.
    enum class Axis : std::uint8_t {
        X,
        Y,
    };

    // Whether the odd or the even columns or rows shift.
    enum class Index : std::uint8_t {
        Odd,
        Even,
    };
};

} // namespace haylen::spatial2d

namespace haylen::core {

template <> struct EnumNames<haylen::spatial2d::Stagger2D::Axis> : EnumTable<haylen::spatial2d::Stagger2D::Axis> {
    static constexpr std::array<Entry, 2> kNames{{{"x", Value::X}, {"y", Value::Y}}};
};

template <> struct EnumNames<haylen::spatial2d::Stagger2D::Index> : EnumTable<haylen::spatial2d::Stagger2D::Index> {
    static constexpr std::array<Entry, 2> kNames{{{"odd", Value::Odd}, {"even", Value::Even}}};
};

} // namespace haylen::core
