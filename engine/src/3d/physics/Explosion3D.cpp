#include "haylen/3d/physics/Explosion3D.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <stdexcept>

#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/math/Obb3D.hpp"

namespace haylen::physics3d {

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

std::optional<RaycastHit3D> Explosion3D::findSurface(PhysicsWorld3D& world, const Body3D& body, const Options& options, math::Vec3 toward, std::vector<RaycastHit3D>& surfaces) {
    const math::Vec3 offset = toward - options.center;
    const float length = offset.getLength();
    if (length <= 0.0F) {
        return std::nullopt;
    }

    world.raycastAll({.origin = options.center, .direction = offset / length, .length = options.radius}, surfaces, {.mask = options.mask});
    std::erase_if(surfaces, [&body](const RaycastHit3D& each) { return each.body != body; });
    const auto closest = std::ranges::min_element(surfaces, {}, [](const RaycastHit3D& each) { return each.hit.distance; });
    return closest == surfaces.end() ? std::nullopt : std::optional(*closest);
}

// A ray from the center toward the center of mass of each body finds the point of its surface that faces the blast, and with occlusion the body in front of it. A second ray goes toward the near side of its box, so a long body whose center lies far away takes the blast at the end that it reaches.
std::vector<Explosion3D::Hit> Explosion3D::explode(PhysicsWorld3D& world, const Options& options) {
    if (!std::isfinite(options.radius) || options.radius <= 0.0F || !std::isfinite(options.impulse)) {
        throw std::invalid_argument("An explosion needs a positive and finite \"radius\" and a finite \"impulse\".");
    }

    std::vector<Body3D> reached;
    std::vector<RaycastHit3D> surfaces;
    world.querySphere({.center = options.center, .radius = options.radius}, reached, {.mask = options.mask});
    std::vector<Hit> hits;
    for (Body3D& body : reached) {
        if (body.getType() != Body3D::Type::Dynamic) {
            continue;
        }

        const math::Vec3 middle = body.getWorldCenter();
        const math::Vec3 offset = middle - options.center;
        const float length = offset.getLength();
        if (options.occlusion && length > 0.0F) {
            const std::optional<RaycastHit3D> first = world.raycast({.origin = options.center, .direction = offset / length, .length = length}, {.mask = options.mask});
            if (first && first->body != body) {
                continue;
            }
        }

        const Body3D::Transform transform = body.getTransform();
        const math::Box3D bounds = body.getShape()->getBounds();
        const math::Obb3D box{.center = transform.position + transform.rotation.rotate(bounds.getCenter()), .rotation = transform.rotation, .halfExtents = (bounds.max - bounds.min) * 0.5F};
        const math::Vec3 side = box.getClosestPoint(options.center);
        const std::optional<RaycastHit3D> facing = findSurface(world, body, options, middle, surfaces);
        const std::optional<RaycastHit3D> near = findSurface(world, body, options, side, surfaces);
        const math::Vec3 point = facing ? facing->hit.point : (near ? near->hit.point : side);

        const math::Vec3 away = point - options.center;
        const float distance = away.getLength();
        const float reach = near ? std::min(near->hit.distance, distance) : distance;
        const math::Vec3 direction = distance > 0.0F ? away / distance : (length > 0.0F ? offset / length : math::Vec3{0.0F, 1.0F, 0.0F});
        const math::Vec3 impulse = direction * (options.impulse * fade(options.falloff, reach / options.radius));
        body.applyImpulse(impulse, point);
        hits.push_back({.body = body, .point = point, .impulse = impulse});
    }

    return hits;
}

} // namespace haylen::physics3d
