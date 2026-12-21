#pragma once

#include <cstdint>
#include <optional>

#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/math/RayHit2D.hpp"

namespace haylen::physics2d {

// A hit of a ray cast or a shape cast of a 2D world, in world units: where the cast met the surface of the body, as `math::RayHit2D` describes it with the fraction of the cast and how far it traveled, the body it hit, and the index of the child of a compound that it hit as `shape`, which is nothing for a body of another shape. A shape cast that starts overlapping a body hits it at the fraction 0 with a zero normal.
struct RaycastHit2D {
    math::RayHit2D hit{};
    Body2D body;
    std::optional<std::uint32_t> shape{};
};

} // namespace haylen::physics2d
