#include "haylen/input/PinchMotion.hpp"

#include <cmath>
#include <numbers>

namespace haylen::input {

bool PinchMotion::move(math::Vec2 lead, math::Vec2 other) noexcept {
    const math::Vec2 between = other - lead;
    const float spread = between.getLength();
    const bool apart = spread >= kLeastSpread;
    if (!began && !apart) {
        return false;
    }

    center = (lead + other) * 0.5F;
    if (!began) {
        began = true;
        startSpread = spread;
        startAngle = between.getAngle();
        startCenter = center;
    }

    if (apart) {
        scale = spread / startSpread;
        rotation = std::remainder(between.getAngle() - startAngle, 2.0F * std::numbers::pi_v<float>);
    }

    return true;
}

} // namespace haylen::input
