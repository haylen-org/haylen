#pragma once

#include <cstdint>
#include <optional>

#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

// Where a ray or a swept shape meets a body of the world, with the index of the child of the compound of the body that it met as `shape`, which is nothing for a body of another shape. The fraction runs from 0 at the start of the cast to 1 at its end, and the distance measures the same span in world units. Shape casts that start overlapping a shape hit it at fraction 0 with a zero normal.
struct RaycastHit2D {
    Body2D body;
    std::optional<std::uint32_t> shape{};
    math::Vec2 point{};
    math::Vec2 normal{};
    float fraction = 0.0F;
    float distance = 0.0F;
};

} // namespace haylen::physics2d
