#pragma once

#include <cstdint>

#include "haylen/math/RayHit2D.hpp"

namespace haylen::navigation2d {

// Where a ray along a navigation mesh met a wall: the point, the normal of the wall, how far the ray went and that distance as a share of its length, with the polygon that the ray stopped in. A ray whose start lies off the mesh stops at its start, with no normal and no polygon.
struct NavRayHit2D {
    math::RayHit2D hit;
    std::uint64_t polygon = 0;
};

} // namespace haylen::navigation2d
