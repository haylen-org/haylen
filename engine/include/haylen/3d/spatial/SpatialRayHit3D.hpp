#pragma once

#include <cstdint>

#include "haylen/math/RayHit3D.hpp"

namespace haylen::spatial3d {

// Where a ray meets the bounds of an entry of a spatial structure: the id of the entry and the hit of the ray. Bounds are solid, so a ray that starts inside them hits at distance zero with a zero normal.
struct SpatialRayHit3D {
    std::uint64_t id = 0;
    math::RayHit3D hit;
};

} // namespace haylen::spatial3d
