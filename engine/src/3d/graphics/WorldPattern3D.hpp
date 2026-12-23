#pragma once

#include <cmath>

#include "haylen/math/DVec3.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// The patterns that lie along the world, such as the textures of a projection and of the caps of clip planes, start again after whole kilometers, as `kHaylenWorldRepeat` of `haylen/3d/sampling3d.glsl` says. The meters are left out in numbers of 64 bits, so a pattern far from the origin keeps its place.
class WorldPattern3D {
  public:
    static constexpr double kRepeat = 1000.0;

    [[nodiscard]] static float wrap(double meters) noexcept {
        return static_cast<float>(std::remainder(meters, kRepeat));
    }

    [[nodiscard]] static math::Vec3 wrap(const math::DVec3& place) noexcept {
        return {wrap(place.x), wrap(place.y), wrap(place.z)};
    }
};

} // namespace haylen::graphics3d
