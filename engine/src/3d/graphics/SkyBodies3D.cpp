#include "3d/graphics/SkyBodies3D.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <span>

#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::graphics3d {

SkyBodies3D SkyBodies3D::find(const RenderWorld3D& world) {
    using Light3D = lighting3d::Light3D;
    const std::span<const Light3D> lights = world.getLights();
    SkyBodies3D bodies;
    float sunStrength = 0.0F;
    float moonStrength = 0.0F;
    bool named = false;
    for (std::uint32_t place = 0; place < lights.size(); ++place) {
        const Light3D& light = lights[place];
        if (light.type != Light3D::Type::Directional || !light.visible || light.skyBody == Light3D::SkyBody::None) {
            continue;
        }

        const math::Color color = light.getLinearColor();
        const math::Vec3 shine = math::Vec3{color.r, color.g, color.b} * light.getStandardIntensity();
        const float strength = math::Vec3::dot(shine, {0.2126F, 0.7152F, 0.0722F});
        if (strength <= 0.0F) {
            continue;
        }

        const bool isMoon = light.skyBody == Light3D::SkyBody::Moon;
        const bool names = light.skyBody == Light3D::SkyBody::Sun;
        if (!isMoon && named && !names) {
            continue;
        }

        Body& body = isMoon ? bodies.moon : bodies.sun;
        float& strongest = isMoon ? moonStrength : sunStrength;
        const bool first = !body.shines() || (names && !named);
        const bool wins = first || strength > strongest || (strength == strongest && world.getLightAt(place).slot < world.getLightAt(body.place).slot);
        if (!wins) {
            continue;
        }

        named = named || names;
        strongest = strength;
        body = {.toward = -light.direction, .edge = light.sourceAngle * 0.5F, .light = shine, .place = place};
    }

    return bodies;
}

void SkyBodies3D::turn(const math::Quat& rotation) noexcept {
    sun.toward = rotation.rotate(sun.toward);
    moon.toward = rotation.rotate(moon.toward);
}

void SkyBodies3D::lightMoon() noexcept {
    if (!sun.shines() || !moon.shines()) {
        return;
    }

    const double apart = math::Vec3::dot(sun.toward, moon.toward);
    moon.phase = getPhaseShare(std::acos(std::clamp(-apart, -1.0, 1.0)));
}

float SkyBodies3D::getPhaseShare(double angle) noexcept {
    if (angle < kPhaseEnd) {
        return 1.0F;
    }

    if (angle > std::numbers::pi - kPhaseEnd) {
        return 0.0F;
    }

    const double half = angle * 0.5;
    const double share = 1.0 - std::sin(half) * std::tan(half) * std::log(1.0 / std::tan(angle * 0.25));
    return static_cast<float>(std::clamp(share, 0.0, 1.0));
}

bool SkyBodies3D::isNear(const SkyBodies3D& other) const noexcept {
    return isNear(sun, other.sun) && isNear(moon, other.moon);
}

bool SkyBodies3D::isNear(const Body& first, const Body& second) noexcept {
    if (first.shines() != second.shines()) {
        return false;
    }

    return !first.shines() || (first.light == second.light && first.edge == second.edge && std::abs(first.phase - second.phase) <= kNearPhases && math::Vec3::distanceSquared(first.toward, second.toward) <= kNearDirections * kNearDirections);
}

bool SkyBodies3D::hasJumpedFrom(const SkyBodies3D& before) const noexcept {
    return hasJumped(before.sun, sun) || hasJumped(before.moon, moon);
}

bool SkyBodies3D::hasJumped(const Body& before, const Body& now) noexcept {
    if (before.shines() != now.shines()) {
        return true;
    }

    if (!now.shines()) {
        return false;
    }

    const math::Vec3 change = getHue(now) - getHue(before);
    const float strongest = std::max({std::abs(change.x), std::abs(change.y), std::abs(change.z)});
    return strongest > kJumpShare || math::Vec3::distanceSquared(before.toward, now.toward) > kJumpAngle * kJumpAngle;
}

// The light of a body that shines, with its strongest channel at 1.
math::Vec3 SkyBodies3D::getHue(const Body& body) noexcept {
    return body.light / std::max({body.light.x, body.light.y, body.light.z});
}

} // namespace haylen::graphics3d
