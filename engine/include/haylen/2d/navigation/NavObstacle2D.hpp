#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::navigation2d {

// A shape that carves the mesh while it stands, such as a crate, a cart or a closed gate. A circle stands around `position` with its `radius`, a box around `position` with its `halfExtents`, and a polygon has its `points` around `position`, both turned by `rotation` radians. Paths keep the radius of their agent away from an obstacle as from every wall.
struct NavObstacle2D {
    enum class Shape : std::uint8_t {
        Circle,
        Box,
        Polygon,
    };

    Shape shape = Shape::Circle;
    math::Vec2 position;
    float radius = 16.0F;
    math::Vec2 halfExtents{16.0F, 16.0F};
    float rotation = 0.0F;
    std::vector<math::Vec2> points{};

    static constexpr std::size_t kMaxPoints = 256;

    [[nodiscard]] static NavObstacle2D circle(math::Vec2 center, float radius) {
        return {.shape = Shape::Circle, .position = center, .radius = radius};
    }
    [[nodiscard]] static NavObstacle2D box(math::Vec2 center, math::Vec2 halfExtents, float rotation = 0.0F) {
        return {.shape = Shape::Box, .position = center, .halfExtents = halfExtents, .rotation = rotation};
    }
    [[nodiscard]] static NavObstacle2D polygon(math::Vec2 position, std::vector<math::Vec2> points, float rotation = 0.0F) {
        return {.shape = Shape::Polygon, .position = position, .rotation = rotation, .points = std::move(points)};
    }

    // Throws `std::invalid_argument` for a place that is not finite, for a size of its shape that is no finite number above zero and for a polygon of fewer than 3 or more than `kMaxPoints` points.
    void validate() const;

    friend bool operator==(const NavObstacle2D&, const NavObstacle2D&) = default;
};

} // namespace haylen::navigation2d

namespace haylen::core {

template <> struct EnumNames<navigation2d::NavObstacle2D::Shape> : EnumTable<navigation2d::NavObstacle2D::Shape> {
    static constexpr std::array<Entry, 3> kNames{{{"circle", Value::Circle}, {"box", Value::Box}, {"polygon", Value::Polygon}}};
};

} // namespace haylen::core
