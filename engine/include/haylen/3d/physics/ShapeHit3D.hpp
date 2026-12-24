#pragma once

#include <cstdint>
#include <optional>

#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

// A body that a shape overlaps where it stands, in meters: the deepest point of the overlap on the surface of the body, the unit normal of that surface, which points the way that pushes the shape out of the body, and how deep the shape reaches into the body. The shape is the index of the part of a compound that the shape overlaps, and nothing for a body of another shape.
struct ShapeHit3D {
    Body3D body;
    math::Vec3 point{};
    math::Vec3 normal{};
    float depth = 0.0F;
    std::optional<std::uint32_t> shape{};
};

} // namespace haylen::physics3d
