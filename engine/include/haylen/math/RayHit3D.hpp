#pragma once

#include "haylen/math/Vec3.hpp"

namespace haylen::math {

// Where a 3D ray hits a shape: the point and the normal of the surface, which faces the ray, how far the ray traveled to the point and that distance as a share of the length of the ray, from 0 at its origin to 1 at its end, which is 0 for a ray without end or without length.
struct RayHit3D {
    Vec3 point;
    Vec3 normal{};
    float distance = 0.0F;
    float fraction = 0.0F;
};

} // namespace haylen::math
