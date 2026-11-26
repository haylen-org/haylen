#include "haylen/3d/physics/Explosion3D.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "haylen/3d/physics/World.hpp"

namespace haylen::physics3d {

const std::array<std::pair<std::string_view, Explosion3D::Falloff>, 3> Explosion3D::kFalloffNames{{{"none", Falloff::None}, {"linear", Falloff::Linear}, {"quadratic", Falloff::Quadratic}}};

std::optional<Explosion3D::Falloff> Explosion3D::falloffFromName(std::string_view name) noexcept {
    const auto found = std::ranges::find(kFalloffNames, name, &std::pair<std::string_view, Falloff>::first);
    return found != kFalloffNames.end() ? std::optional(found->second) : std::nullopt;
}

std::string_view Explosion3D::falloffName(Falloff value) noexcept {
    return std::ranges::find(kFalloffNames, value, &std::pair<std::string_view, Falloff>::second)->first;
}

float Explosion3D::fade(Falloff falloff, float share) noexcept {
    const float left = std::max(0.0F, 1.0F - share);
    switch (falloff) {
    case Falloff::None:
        return 1.0F;
    case Falloff::Linear:
        return left;
    case Falloff::Quadratic:
        break;
    }

    return left * left;
}

// A ray from the center toward the center of mass of each body finds the point of its surface that faces the blast, and with occlusion the body in front of it.
std::vector<Explosion3D::Hit> Explosion3D::explode(World& world, const Options& options) {
    if (!std::isfinite(options.radius) || options.radius <= 0.0F || !std::isfinite(options.impulse)) {
        throw std::invalid_argument("An explosion needs a positive and finite \"radius\" and a finite \"impulse\".");
    }

    std::vector<Body> reached;
    world.querySphere({.center = options.center, .radius = options.radius}, reached, {.mask = options.mask});
    std::vector<Hit> hits;
    for (Body& body : reached) {
        if (body.getType() != Body::Type::Dynamic) {
            continue;
        }

        const math::Vec3 middle = body.getWorldCenter();
        const math::Vec3 offset = middle - options.center;
        const float length = offset.getLength();
        math::Vec3 point = middle;
        if (length > 0.0F) {
            const std::optional<RaycastHit3D> facing = world.raycast({.origin = options.center, .direction = offset / length, .length = length}, {.mask = options.mask});
            if (options.occlusion && facing && facing->body != body) {
                continue;
            }

            point = facing && facing->body == body ? facing->hit.point : middle;
        }

        const math::Vec3 away = point - options.center;
        const float distance = away.getLength();
        const math::Vec3 direction = distance > 0.0F ? away / distance : (length > 0.0F ? offset / length : math::Vec3{0.0F, 1.0F, 0.0F});
        const math::Vec3 impulse = direction * (options.impulse * fade(options.falloff, distance / options.radius));
        body.applyImpulse(impulse, point);
        hits.push_back({.body = body, .point = point, .impulse = impulse});
    }

    return hits;
}

} // namespace haylen::physics3d
