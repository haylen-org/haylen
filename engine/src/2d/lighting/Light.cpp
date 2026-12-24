#include "haylen/2d/lighting/Light.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <vector>

#include "2d/lighting/ShadowMap.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::lighting2d {

float Light::falloff(float distance) noexcept {
    const float strength = 1.0F - math::Math::smoothstep(0.0F, 1.0F, distance);
    return strength * strength;
}

math::Color Light::illuminate(math::Color ambient, std::span<const Light> lights, math::Vec2 point, std::uint8_t lightMask, int layer) noexcept {
    math::Color value = ambient;
    for (const Light& light : lights) {
        if (light.affects(lightMask, layer)) {
            value = light.apply(value, point);
        }
    }

    return value;
}

void Light::validate() const {
    if (type != Type::Directional && !(radius > 0.0F && std::isfinite(radius))) {
        throw std::invalid_argument("A light radius must be positive.");
    }

    if (!(intensity >= 0.0F && std::isfinite(intensity))) {
        throw std::invalid_argument("A light intensity must be zero or positive.");
    }

    if (!(scale.x > 0.0F && scale.y > 0.0F)) {
        throw std::invalid_argument("A light scale must be positive.");
    }

    if (type == Type::Spot && !(innerConeAngle >= 0.0F && innerConeAngle <= outerConeAngle && outerConeAngle > 0.0F && outerConeAngle <= math::Math::kPi)) {
        throw std::invalid_argument("A spot light needs an outer angle of at most half a turn from its direction and an inner angle from 0 to the outer angle.");
    }

    if (!(height >= 0.0F)) {
        throw std::invalid_argument("A light height must be zero or positive.");
    }

    if (layerMin > layerMax) {
        throw std::invalid_argument("A light layer range needs \"layerMin\" at most \"layerMax\".");
    }

    if (!(shadowSmoothness >= 0.0F)) {
        throw std::invalid_argument("A light shadow smoothness must be zero or positive.");
    }
}

bool Light::affects(std::uint8_t lightMask, int layer) const noexcept {
    const int clamped = std::clamp(layer, kLowestLayer, kHighestLayer);
    return (lightMask & itemMask) != 0 && clamped >= std::clamp(layerMin, kLowestLayer, kHighestLayer) && clamped <= std::clamp(layerMax, kLowestLayer, kHighestLayer);
}

float Light::getStrengthAt(math::Vec2 point) const noexcept {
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

math::Color Light::apply(math::Color below, math::Vec2 point) const noexcept {
    if (!visible) {
        return below;
    }

    const float strength = getStrengthAt(point);
    const float energy = intensity * color.a;
    const math::Color light{color.r * energy, color.g * energy, color.b * energy, below.a};
    switch (blend) {
    case Blend::Add:
        return {below.r + light.r * strength, below.g + light.g * strength, below.b + light.b * strength, below.a};
    case Blend::Subtract:
        return {below.r - light.r * strength, below.g - light.g * strength, below.b - light.b * strength, below.a};
    case Blend::Mix:
        return math::Color::lerp(below, light, std::clamp(strength, 0.0F, 1.0F));
    case Blend::Max:
        return {std::max(below.r, light.r * strength), std::max(below.g, light.g * strength), std::max(below.b, light.b * strength), below.a};
    }

    return below;
}

bool Light::isShadowedAt(math::Vec2 point, std::span<const Occluder> occluders) const {
    for (const Occluder& occluder : occluders) {
        occluder.validate();
    }

    if (!castsShadows) {
        return false;
    }

    std::vector<ShadowMap::Segment> segments;
    for (const Occluder& occluder : occluders) {
        ShadowMap::appendSegments(occluder, segments);
    }

    return ShadowMap::blocks(*this, segments, point);
}

} // namespace haylen::lighting2d
