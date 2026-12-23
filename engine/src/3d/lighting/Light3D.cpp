#include "haylen/3d/lighting/Light3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <stdexcept>

namespace haylen::lighting3d {

// The direction keeps its way at a length of 1, and the width axis of a rectangle light turns to cross it at a length of 1. The angles of a cone matter only to a spot light and the size and the width axis only to a rectangle light, though every light keeps them.
Light3D Light3D::check(const Light3D& value) {
    const auto finite = [](math::Color color) { return std::isfinite(color.r) && std::isfinite(color.g) && std::isfinite(color.b) && std::isfinite(color.a); };
    if (!finite(value.color) || !finite(value.groundColor)) {
        throw std::invalid_argument("The colors of a light must hold finite numbers.");
    }

    if (!(std::isfinite(value.intensity) && value.intensity >= 0.0F)) {
        throw std::invalid_argument("The intensity of a light must be a finite number of 0 or more.");
    }

    if (!(std::isfinite(value.position.x) && std::isfinite(value.position.y) && std::isfinite(value.position.z))) {
        throw std::invalid_argument("The position of a light must hold finite numbers.");
    }

    if (!(std::isfinite(value.range) && value.range > 0.0F)) {
        throw std::invalid_argument("The range of a light must be a finite number of meters above 0.");
    }

    const float length = value.direction.getLength();
    if (!(std::isfinite(length) && length > 0.0F)) {
        throw std::invalid_argument("The direction of a light must be a finite vector longer than 0.");
    }

    if (!(value.innerConeAngle >= 0.0F && value.innerConeAngle < value.outerConeAngle && value.outerConeAngle <= math::Math::kHalfPi)) {
        throw std::invalid_argument("The cone of a light must run from an inner angle of 0 or more to a larger outer angle of at most a right angle, pi / 2 radians.");
    }

    // One shadow map covers the cone of a spot light, which a perspective covers only below a right angle on each side.
    if (value.type == Type::Spot && value.castsShadows && !(value.outerConeAngle < math::Math::kHalfPi)) {
        throw std::invalid_argument("The outer angle of a spot light that casts shadows must stay below a right angle, pi / 2 radians, since one shadow map covers its cone.");
    }

    if (value.shadowCascades < 1 || value.shadowCascades > kMaxShadowCascades) {
        throw std::invalid_argument(std::format("The shadows of a light take from 1 to {} cascades.", kMaxShadowCascades));
    }

    if (!(std::isfinite(value.shadowDistance) && value.shadowDistance > 0.0F)) {
        throw std::invalid_argument("The shadow distance of a light must be a finite number of meters above 0.");
    }

    if (!(std::isfinite(value.shadowBias) && value.shadowBias >= 0.0F && std::isfinite(value.shadowNormalBias) && value.shadowNormalBias >= 0.0F)) {
        throw std::invalid_argument("The shadow biases of a light must be finite numbers of texels of 0 or more.");
    }

    if (!(std::isfinite(value.sourceRadius) && value.sourceRadius >= 0.0F)) {
        throw std::invalid_argument("The source radius of a light must be a finite number of meters of 0 or more.");
    }

    if (!(value.sourceAngle >= 0.0F && value.sourceAngle <= kMaxSourceAngle)) {
        throw std::invalid_argument(std::format("The source angle of a light must run from 0 to {} radians.", kMaxSourceAngle));
    }

    if (!(value.shadowBlur >= 0.0F && value.shadowBlur <= kMaxShadowBlur)) {
        throw std::invalid_argument(std::format("The shadow blur of a light must run from 0 to {} texels.", kMaxShadowBlur));
    }

    if (!(value.shadowIntensity >= 0.0F && value.shadowIntensity <= 1.0F)) {
        throw std::invalid_argument("The shadow intensity of a light must run from 0 to 1.");
    }

    if (!(std::isfinite(value.size.x) && std::isfinite(value.size.y) && value.size.x > 0.0F && value.size.y > 0.0F)) {
        throw std::invalid_argument("The size of a light must be a finite width and height in meters above 0.");
    }

    const float planeLength = value.shadowPlane.normal.getLength();
    if (!(std::isfinite(planeLength) && planeLength > 0.0F && std::isfinite(value.shadowPlane.distance))) {
        throw std::invalid_argument("The shadow plane of a light must have a finite normal longer than 0 and a finite distance.");
    }

    if (value.profile && value.type != Type::Point) {
        throw std::invalid_argument("Only a point light shines by a profile.");
    }

    Light3D checked = value;
    checked.direction = value.direction / length;
    checked.shadowPlane = math::Plane3D::fromNormal(value.shadowPlane.normal, value.shadowPlane.distance);
    if (value.type != Type::Rectangle && !value.profile) {
        return checked;
    }

    if (value.type == Type::Rectangle && value.castsShadows) {
        throw std::invalid_argument("A rectangle light casts no shadows, so it cannot ask to cast them.");
    }

    // The width axis of a rectangle light and of a light with a profile turns across the direction, which keeps its direction.
    const math::Vec3 across = value.widthAxis - checked.direction * math::Vec3::dot(value.widthAxis, checked.direction);
    const float acrossLength = across.getLength();
    if (!(std::isfinite(acrossLength) && acrossLength > 1e-4F * std::max(value.widthAxis.getLength(), 1e-30F))) {
        throw std::invalid_argument(std::format("The width axis of a {} must be a finite vector that does not lie along its direction.", value.profile ? "light with a profile" : "rectangle light"));
    }

    checked.widthAxis = across / acrossLength;
    return checked;
}

} // namespace haylen::lighting3d
