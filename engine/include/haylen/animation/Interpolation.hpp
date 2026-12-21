#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::animation {

// How the values of a track come between two keys, in 2D and in 3D alike: the value of the key before, a straight line, which is the shortest arc for rotations, a cubic Hermite spline through the tangents of the keys, or a cubic Bezier curve through the handles of the keys.
enum class Interpolation : std::uint8_t {
    Step,
    Linear,
    CubicSpline,
    Bezier,
};

} // namespace haylen::animation

namespace haylen::core {

template <> struct EnumNames<haylen::animation::Interpolation> : EnumTable<haylen::animation::Interpolation> {
    static constexpr std::array<Entry, 4> kNames{{{"step", Value::Step}, {"linear", Value::Linear}, {"cubicSpline", Value::CubicSpline}, {"bezier", Value::Bezier}}};
};

} // namespace haylen::core
