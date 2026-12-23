#include "haylen/math/Cylindrical.hpp"

#include "haylen/math/Math.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::math {

Cylindrical Cylindrical::fromVector(Vec3 point) noexcept {
    const bool onAxis = point.x == 0.0F && point.z == 0.0F;
    return {.radius = Vec2{point.x, point.z}.getLength(), .azimuth = onAxis ? 0.0F : Math::atan2(point.x, point.z), .height = point.y};
}

Vec3 Cylindrical::toVector() const noexcept {
    return {radius * Math::sin(azimuth), height, radius * Math::cos(azimuth)};
}

} // namespace haylen::math
