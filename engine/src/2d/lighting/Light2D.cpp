#include "haylen/2d/lighting/Light2D.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <vector>

#include "2d/lighting/ShadowMap2D.hpp"
#include "haylen/math/AngleLimit.hpp"
#include "haylen/math/Math.hpp"
#include "math/ColorCheck.hpp"

namespace haylen::lighting2d {

float Light2D::falloff(float distance) noexcept {
    const float strength = 1.0F - math::Math::smoothstep(0.0F, 1.0F, distance);
    return strength * strength;
}

math::Color Light2D::illuminate(math::Color ambient, std::span<const Light2D> lights, math::Vec2 point, std::uint8_t lightMask, int layer) noexcept {
    return ShadowMap2D::illuminate(ambient, lights, {}, point, lightMask, layer);
}

math::Color Light2D::illuminate(math::Color ambient, std::span<const Light2D> lights, std::span<const Occluder2D> occluders, math::Vec2 point, std::uint8_t lightMask, int layer) {
    std::vector<ShadowMap2D::Segment> segments;
    for (const Occluder2D& occluder : occluders) {
        occluder.validate();
        ShadowMap2D::appendSegments(occluder, segments);
    }

    return ShadowMap2D::illuminate(ambient, lights, segments, point, lightMask, layer);
}

void Light2D::validate() const {
    if (!position.isFinite() || !std::isfinite(rotation)) {
        throw std::invalid_argument("A light position and rotation must be finite numbers.");
    }

    if (type != Type::Directional && !(radius > 0.0F && std::isfinite(radius))) {
        throw std::invalid_argument("A light radius must be positive.");
    }

    if (!(intensity >= 0.0F && std::isfinite(intensity))) {
        throw std::invalid_argument("A light intensity must be zero or positive.");
    }

    if (!(scale.x > 0.0F && scale.y > 0.0F && scale.isFinite())) {
        throw std::invalid_argument("A light scale must be positive.");
    }

    if (type == Type::Spot && !(innerConeAngle >= 0.0F && innerConeAngle <= outerConeAngle && outerConeAngle > 0.0F && math::AngleLimit::halfTurn().holds(outerConeAngle))) {
        throw std::invalid_argument("A spot light needs an outer angle of at most half a turn from its direction and an inner angle from 0 to the outer angle.");
    }

    if (!(height >= 0.0F && std::isfinite(height))) {
        throw std::invalid_argument("A light height must be zero or positive.");
    }

    if (layerMin > layerMax) {
        throw std::invalid_argument("A light layer range needs \"layerMin\" at most \"layerMax\".");
    }

    if (!(shadowSmoothness >= 0.0F && std::isfinite(shadowSmoothness))) {
        throw std::invalid_argument("A light shadow smoothness must be zero or positive.");
    }

    math::ColorCheck::check(color, "color", "a light");
    math::ColorCheck::check(shadowColor, "shadowColor", "a light");
}

bool Light2D::affects(std::uint8_t lightMask, int layer) const noexcept {
    const int clamped = std::clamp(layer, kLowestLayer, kHighestLayer);
    return (lightMask & itemMask) != 0 && clamped >= std::clamp(layerMin, kLowestLayer, kHighestLayer) && clamped <= std::clamp(layerMax, kLowestLayer, kHighestLayer);
}

float Light2D::getStrengthAt(math::Vec2 point) const noexcept {
    if (type == Type::Directional) {
        return 1.0F;
    }

    const math::Vec2 offset = point - position;
    const math::Vec2 local = offset.rotated(-rotation) / (scale * radius);
    float strength = falloff(local.getLength());
    if (type == Type::Spot) {
        const float distance = offset.getLength();
        const float along = distance > 0.0F ? math::Vec2::dot(offset / distance, math::Vec2::fromAngle(rotation)) : 1.0F;
        const float outer = std::cos(outerConeAngle);
        strength *= math::Math::smoothstep(outer, std::max(std::cos(innerConeAngle), outer + kConeEdge), along);
    }

    return strength;
}

math::Color Light2D::apply(math::Color below, math::Vec2 point, bool shadowed) const noexcept {
    if (!visible) {
        return below;
    }

    // The light pass mixes a mixed light by what its shadow leaves of it, and every other light toward its shadow color.
    const float shade = shadowed ? shadowColor.a : 0.0F;
    const float strength = getStrengthAt(point);
    const float energy = intensity * color.a;
    math::Color light{color.r * energy, color.g * energy, color.b * energy, below.a};
    if (blend == Blend::Mix) {
        return math::Color::lerp(below, light, std::clamp(strength * (1.0F - shade), 0.0F, 1.0F));
    }

    light = math::Color::lerp(light, {shadowColor.r, shadowColor.g, shadowColor.b, below.a}, shade);
    switch (blend) {
    case Blend::Add:
        return {below.r + light.r * strength, below.g + light.g * strength, below.b + light.b * strength, below.a};
    case Blend::Subtract:
        return {below.r - light.r * strength, below.g - light.g * strength, below.b - light.b * strength, below.a};
    case Blend::Mix:
        break;
    case Blend::Max:
        return {std::max(below.r, light.r * strength), std::max(below.g, light.g * strength), std::max(below.b, light.b * strength), below.a};
    }

    return below;
}

bool Light2D::isShadowedAt(math::Vec2 point, std::span<const Occluder2D> occluders) const {
    for (const Occluder2D& occluder : occluders) {
        occluder.validate();
    }

    if (!castsShadows) {
        return false;
    }

    std::vector<ShadowMap2D::Segment> segments;
    for (const Occluder2D& occluder : occluders) {
        ShadowMap2D::appendSegments(occluder, segments);
    }

    return ShadowMap2D::blocks(*this, segments, point);
}

} // namespace haylen::lighting2d
