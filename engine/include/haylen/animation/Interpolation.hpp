// The command "haylen engine contract" generates this file from `engine/contract/animation.json`, and the digest of the rest of the file is `c0f00407d354871c4b773965ebb880de01847ba42e050289eafeac203b16cd96`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::animation {
// How the values of a track come between two keys, in 2D and in 3D alike: the value of the key before, a straight line, a cubic Hermite spline or a cubic Bezier curve.
enum class Interpolation : std::uint32_t {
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
