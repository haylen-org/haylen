#include "haylen/3d/lighting/Light3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <stdexcept>
#include <string_view>

#include "haylen/graphics/TextureResource.hpp"
#include "math/AngleLimit.hpp"

namespace haylen::lighting3d {

// The direction keeps its way at a length of 1, and the width axis of a rectangle or disk light turns to cross it at a length of 1. The angles of a cone matter only to a spot light and the size and the width axis only to a rectangle or disk light, though every light keeps them.
Light3D Light3D::check(const Light3D& value) {
    const auto finite = [](math::Color color) { return std::isfinite(color.r) && std::isfinite(color.g) && std::isfinite(color.b) && std::isfinite(color.a); };
    if (!finite(value.color) || !finite(value.groundColor)) {
        throw std::invalid_argument("The colors of a light must hold finite numbers.");
    }

    if (!std::isfinite(value.intensity)) {
        throw std::invalid_argument("The intensity of a light must be a finite number.");
    }

    if (value.intensityUnit == IntensityUnit::Lumens && !value.isPositional()) {
        throw std::invalid_argument("Only a point, spot, rectangle or disk light takes its intensity in lumens, since a directional, ambient or hemisphere light has no end.");
    }

    if (!(value.temperature >= kMinTemperature && value.temperature <= kMaxTemperature)) {
        throw std::invalid_argument(std::format("The temperature of a light must run from {} to {} kelvin.", kMinTemperature, kMaxTemperature));
    }

    if (!(std::isfinite(value.specular) && value.specular >= 0.0F)) {
        throw std::invalid_argument("The specular share of a light must be a finite number of 0 or more.");
    }

    if (!(value.fogIntensity >= 0.0F && value.fogIntensity <= kMaxFogIntensity)) {
        throw std::invalid_argument("The fog intensity of a light must be a number from 0 to 100.");
    }

    if (!(std::isfinite(value.position.x) && std::isfinite(value.position.y) && std::isfinite(value.position.z))) {
        throw std::invalid_argument("The position of a light must hold finite numbers.");
    }

    if (!(std::isfinite(value.range) && value.range > 0.0F)) {
        throw std::invalid_argument("The range of a light must be a finite number of meters above 0.");
    }

    if (!(value.maxDistance > 0.0F) || !std::isfinite(value.fadeDistance) || value.fadeDistance < 0.0F) {
        throw std::invalid_argument("The largest distance of a light must be a number of meters above 0, and its fade a finite number of meters of 0 or more.");
    }

    const float length = value.direction.getLength();
    if (!(std::isfinite(length) && length > 0.0F)) {
        throw std::invalid_argument("The direction of a light must be a finite vector longer than 0.");
    }

    const float outerConeAngle = math::AngleLimit::quarterTurn().toExact(value.outerConeAngle);
    if (!math::AngleLimit::quarterTurn().holds(value.outerConeAngle) || !(value.innerConeAngle >= 0.0F && value.innerConeAngle < outerConeAngle)) {
        throw std::invalid_argument("The cone of a light must run from an inner angle of 0 or more to a larger outer angle of at most a right angle, pi / 2 radians.");
    }

    // One shadow map covers the cone of a spot light, which a perspective covers only below a right angle on each side.
    if (value.type == Type::Spot && value.castsShadows && !(outerConeAngle < math::Math::kHalfPi)) {
        throw std::invalid_argument("The outer angle of a spot light that casts shadows must stay below a right angle, pi / 2 radians, since one shadow map covers its cone.");
    }

    if (value.shadowMapSize && !isShadowMapSize(*value.shadowMapSize)) {
        throw std::invalid_argument(std::format("The shadow maps of a light take a power of 2 from {} to {} texels on a side.", kMinShadowMapSize, kMaxShadowMapSize));
    }

    if (value.shadowCascades && (*value.shadowCascades < 1 || *value.shadowCascades > kMaxShadowCascades)) {
        throw std::invalid_argument(std::format("The shadows of a light take from 1 to {} cascades.", kMaxShadowCascades));
    }

    if (value.shadowDistance && !(std::isfinite(*value.shadowDistance) && *value.shadowDistance > 0.0F)) {
        throw std::invalid_argument("The shadow distance of a light must be a finite number of meters above 0.");
    }

    const auto isShare = [](float share) { return share >= 0.0F && share <= 1.0F; };
    if (!isShare(value.shadowCascadeSplit) || !isShare(value.shadowCascadeBlend) || !isShare(value.shadowDistanceFade)) {
        throw std::invalid_argument("The cascade split, the cascade blend and the distance fade of the shadows of a light must run from 0 to 1.");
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

    if (!(value.shadowLeakReduction >= 0.0F && value.shadowLeakReduction <= kMaxShadowLeakReduction)) {
        throw std::invalid_argument(std::format("The shadow leak reduction of a light must run from 0 to {}.", kMaxShadowLeakReduction));
    }

    if (!(value.shadowIntensity >= 0.0F && value.shadowIntensity <= 1.0F)) {
        throw std::invalid_argument("The shadow intensity of a light must run from 0 to 1.");
    }

    if (value.shadowMask != ShadowMask::None && !value.canCastShadows()) {
        throw std::invalid_argument("Only a directional, point or spot light takes its shadows from a shadow mask.");
    }

    if (value.shadowMask != ShadowMask::None && value.castsShadows && value.shadowMethod != ShadowMethod::Map) {
        throw std::invalid_argument("A light with a shadow mask casts its other shadows through shadow maps. Set its shadow method to \"map\", or its shadow mask to \"none\".");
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

    if (value.cookie.isValid()) {
        if (!value.canCastShadows()) {
            throw std::invalid_argument("Only a directional, point or spot light shines through a cookie.");
        }

        if (value.cookie.getType() != gpu::Device::TextureType::Flat) {
            throw std::invalid_argument("The cookie of a light must be a flat image.");
        }

        value.cookie.getResource()->requireFilterable("The cookie of a light");
    }

    Light3D checked = value;
    checked.outerConeAngle = outerConeAngle;
    checked.direction = value.direction / length;
    checked.shadowPlane = math::Plane3D::fromNormal(value.shadowPlane.normal, value.shadowPlane.distance);
    if (!value.isArea() && !value.profile && !value.cookie.isValid()) {
        return checked;
    }

    std::string_view name = value.type == Type::Disk ? "disk light" : "rectangle light";
    if (!value.isArea()) {
        name = value.profile ? "light with a profile" : "light with a cookie";
    }

    if (value.isArea() && value.castsShadows) {
        throw std::invalid_argument(std::format("A {} casts no shadows, so it cannot ask to cast them.", name));
    }

    // The width axis of a rectangle or disk light and of a light with a profile or a cookie turns across the direction, which keeps its direction.
    const math::Vec3 across = value.widthAxis - checked.direction * math::Vec3::dot(value.widthAxis, checked.direction);
    const float acrossLength = across.getLength();
    if (!(std::isfinite(acrossLength) && acrossLength > 1e-4F * std::max(value.widthAxis.getLength(), 1e-30F))) {
        throw std::invalid_argument(std::format("The width axis of a {} must be a finite vector that does not lie along its direction.", name));
    }

    checked.widthAxis = across / acrossLength;
    return checked;
}

bool Light3D::isPositional() const noexcept {
    return type == Type::Point || type == Type::Spot || isArea();
}

bool Light3D::isArea() const noexcept {
    return type == Type::Rectangle || type == Type::Disk;
}

bool Light3D::canCastShadows() const noexcept {
    return type == Type::Directional || type == Type::Point || type == Type::Spot;
}

float Light3D::getArea() const noexcept {
    const float rectangle = size.x * size.y;
    return type == Type::Disk ? rectangle * math::Math::kPi / 4.0F : rectangle;
}

// A spot light fades by the square of a share that runs evenly over the cosine from its outer to its inner angle, whose mean is a third, and every point of an area light shines with the cosine of its direction, which gathers pi over the half of space.
float Light3D::getStandardIntensity() const noexcept {
    if (intensityUnit == IntensityUnit::Standard) {
        return intensity;
    }

    if (isArea()) {
        return intensity / (math::Math::kPi * getArea());
    }

    if (type == Type::Spot) {
        const float inner = std::cos(innerConeAngle);
        const float outer = std::cos(outerConeAngle);
        return intensity / (2.0F * math::Math::kPi * (1.0F - inner + (inner - outer) / 3.0F));
    }

    return intensity / (profile ? profile->getSolidAngle() : 4.0F * math::Math::kPi);
}

float Light3D::getDistanceShare(float distance) const noexcept {
    const float left = maxDistance - distance;
    if (!isPositional() || left >= fadeDistance) {
        return 1.0F;
    }

    return left > 0.0F ? left / fadeDistance : 0.0F;
}

math::Color Light3D::getLinearColor() const noexcept {
    const math::Color linear = color.getLinear();
    if (temperature == kWhiteTemperature) {
        return linear;
    }

    const math::Vec3 tint = getTemperatureTint(temperature);
    return {linear.r * tint.x, linear.g * tint.y, linear.b * tint.z, linear.a};
}

// The color of a glowing body follows the curve that Krystek fitted to the chromaticity of a black body in the CIE 1960 space, and its ratio to the color of the white temperature keeps that white as it is.
math::Vec3 Light3D::getTemperatureTint(float kelvin) noexcept {
    // clang-format off
    const auto findColor = [](float t) {
        const float u = (0.860117757F + 1.54118254e-4F * t + 1.28641212e-7F * t * t) / (1.0F + 8.42420235e-4F * t + 7.08145163e-7F * t * t);
        const float v = (0.317398726F + 4.22806245e-5F * t + 4.20481691e-8F * t * t) / (1.0F - 2.89741816e-5F * t + 1.61456053e-7F * t * t);
        const float x = 1.5F * u / v;
        const float z = (2.0F - 0.5F * u) / v - 5.0F;
        return math::Vec3{
            std::max(3.2404542F * x - 1.5371385F - 0.4985314F * z, 0.0F),
            std::max(-0.9692660F * x + 1.8760108F + 0.0415560F * z, 0.0F),
            std::max(0.0556434F * x - 0.2040259F + 1.0572252F * z, 0.0F),
        };
    };
    // clang-format on

    const math::Vec3 glowing = findColor(kelvin);
    const math::Vec3 white = findColor(kWhiteTemperature);
    const math::Vec3 ratio{glowing.x / white.x, glowing.y / white.y, glowing.z / white.z};
    return ratio / math::Vec3::dot(ratio, {0.2126F, 0.7152F, 0.0722F});
}

} // namespace haylen::lighting3d
