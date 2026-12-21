#pragma once

#include <cstddef>

#include "haylen/math/Vec2.hpp"

namespace haylen::math {

// Where a ray meets a surface: the point, the normal, which is a unit vector that faces the side the ray came from, or zero when the ray starts inside a solid shape, how far the ray traveled to the point and that distance as a share of the length of the ray, from 0 at its origin to 1 at its end, which is 0 for a ray without end or without length. Casts against lists report the index of the element or edge they hit.
struct RayHit2D {
    Vec2 point{};
    Vec2 normal{};
    float distance = 0.0F;
    float fraction = 0.0F;
    std::size_t index = 0;
};

} // namespace haylen::math
