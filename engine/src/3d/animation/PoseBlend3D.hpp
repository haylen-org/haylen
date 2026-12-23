#pragma once

#include <cmath>

#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::animation3d {

// How a layer of animation puts the value of its clip over the value that the layers under it wrote, by a share from 0 to 1: an override layer moves the value toward its own, and an additive layer adds the difference that `Clip3D::toAdditive` made.
class PoseBlend3D final {
  public:
    [[nodiscard]] static math::Vec3 overrideVector(math::Vec3 base, math::Vec3 value, float share) noexcept {
        return math::Vec3::lerp(base, value, share);
    }

    [[nodiscard]] static math::Quat overrideRotation(const math::Quat& base, const math::Quat& value, float share) noexcept {
        return math::Quat::slerp(base, value.getNormalized(), share).getNormalized();
    }

    [[nodiscard]] static math::Vec3 addPosition(math::Vec3 base, math::Vec3 difference, float share) noexcept {
        return base + difference * share;
    }

    [[nodiscard]] static math::Quat addRotation(const math::Quat& base, const math::Quat& turn, float share) noexcept {
        const math::Quat part = math::Quat::slerp(math::Quat::identity(), turn.getNormalized(), share);
        return (base * part).getNormalized();
    }

    [[nodiscard]] static math::Vec3 addScale(math::Vec3 base, math::Vec3 ratio, float share) noexcept {
        return base * math::Vec3{scaleRatio(ratio.x, share), scaleRatio(ratio.y, share), scaleRatio(ratio.z, share)};
    }

  private:
    // A ratio raised to the share grows a scale evenly, and a mirrored axis, a ratio below zero, flips from half the share on, since no scale lies between a side and its mirror.
    [[nodiscard]] static float scaleRatio(float ratio, float share) noexcept {
        const float grown = math::Math::pow(std::abs(ratio), share);
        return ratio < 0.0F && share >= 0.5F ? -grown : grown;
    }
};

} // namespace haylen::animation3d
