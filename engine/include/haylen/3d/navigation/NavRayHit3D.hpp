#pragma once

#include <cstdint>

#include "haylen/math/RayHit3D.hpp"

namespace haylen::navigation3d {

// Where a ray along a navigation mesh met a wall: the point on the ground, the normal of the wall, how far the ray went and that distance as a share of its length, with the polygon that the ray stopped in. A ray whose start lies off the mesh stops at its start, with no normal and no polygon.
struct NavRayHit3D {
    math::RayHit3D hit;
    std::uint64_t polygon = 0;
};

} // namespace haylen::navigation3d
