#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

#include "haylen/core/EnumNames.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Mat4.hpp"

namespace haylen::graphics {

// One shape that a handle of a gizmo draws, a unit shape that its transform places in the world, in a color whose alpha fades it. A line runs from the origin to `(0, 0, 1)` with a radius of 1, a cone stands on a disc of radius 1 at the origin with its tip at `(0, 0, 1)`, a cube spans -1 to 1 on every axis, a sphere has a radius of 1, a ring is a tube around the circle of radius 1 in the plane `xy` whose radius is `tube` times the radius of the circle, and a quad spans -1 to 1 in the plane `xy`. Whatever draws a gizmo draws these shapes, a renderer of 3D as meshes and a drawer of the screen as their outlines.
struct GizmoPiece {
    enum class Shape : std::uint8_t {
        Line,
        Cone,
        Cube,
        Sphere,
        Ring,
        Quad,
    };

    Shape shape = Shape::Line;
    math::Mat4 transform = math::Mat4::identity();
    math::Color color = math::Color::white();
    float tube = 0.0F;
};

} // namespace haylen::graphics

namespace haylen::core {

template <> struct EnumNames<haylen::graphics::GizmoPiece::Shape> {
    using Value = haylen::graphics::GizmoPiece::Shape;

    static constexpr std::array<std::pair<std::string_view, Value>, 6> kNames{{{"line", Value::Line}, {"cone", Value::Cone}, {"cube", Value::Cube}, {"sphere", Value::Sphere}, {"ring", Value::Ring}, {"quad", Value::Quad}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

} // namespace haylen::core
