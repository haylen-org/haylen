#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::navigation3d {

// A shape that carves the mesh while it stands, such as a crate, a car or a closed gate. A cylinder stands on `position` with its `radius` and `height`, and a box stands around `position` with its `halfExtents`, turned by `yaw` radians around the up axis. The mesh keeps every agent its radius away from an obstacle.
struct NavObstacle3D {
    enum class Shape : std::uint8_t {
        Cylinder,
        Box,
    };

    Shape shape = Shape::Cylinder;
    math::Vec3 position;
    float radius = 0.5F;
    float height = 2.0F;
    math::Vec3 halfExtents{0.5F, 1.0F, 0.5F};
    float yaw = 0.0F;

    [[nodiscard]] static NavObstacle3D cylinder(math::Vec3 base, float radius, float height) noexcept {
        return {.shape = Shape::Cylinder, .position = base, .radius = radius, .height = height};
    }
    [[nodiscard]] static NavObstacle3D box(math::Vec3 center, math::Vec3 halfExtents, float yaw = 0.0F) noexcept {
        return {.shape = Shape::Box, .position = center, .halfExtents = halfExtents, .yaw = yaw};
    }

    friend bool operator==(const NavObstacle3D&, const NavObstacle3D&) = default;
};

} // namespace haylen::navigation3d

namespace haylen::core {

template <> struct EnumNames<navigation3d::NavObstacle3D::Shape> : EnumTable<navigation3d::NavObstacle3D::Shape> {
    static constexpr std::array<Entry, 2> kNames{{{"cylinder", Value::Cylinder}, {"box", Value::Box}}};
};

} // namespace haylen::core
