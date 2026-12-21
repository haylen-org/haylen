#include "haylen/2d/physics/Explosion2D.hpp"

#include <algorithm>
#include <array>
#include <box2d/box2d.h>
#include <optional>
#include <stdexcept>

#include "2d/physics/BodyParts2D.hpp"
#include "2d/physics/Box2DConverter.hpp"
#include "haylen/2d/physics/World2D.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Ray2D.hpp"

namespace haylen::physics2d {

float Explosion2D::scaleAt(const Options& options, float distance) noexcept {
    const float remaining = math::Math::saturate(1.0F - distance / options.radius);
    switch (options.falloff) {
    case Falloff::None:
        return 1.0F;
    case Falloff::Quadratic:
        return remaining * remaining;
    case Falloff::Linear:
        break;
    }

    return remaining;
}

std::vector<Explosion2D::Hit> Explosion2D::apply(World2D& world, const Options& options) {
    if (options.radius <= 0.0F) {
        throw std::invalid_argument("An explosion needs a positive radius.");
    }

    // Every dynamic body keeps the point of its solid parts closest to the center.
    const float scale = world.getPixelsPerMeter();
    const b2Vec2 center = Box2DConverter::toMeters(options.center, scale);
    std::vector<Hit> hits;
    std::vector<float> distances;
    std::vector<Body2D> bodies;
    world.queryCircle({options.center, options.radius}, bodies, {.mask = options.mask});
    for (const Body2D& body : bodies) {
        if (body.getType() != Body2D::Type::Dynamic) {
            continue;
        }

        std::optional<float> nearest;
        math::Vec2 point;
        for (const b2ShapeId part : BodyParts2D::read(body.getId())) {
            const math::Vec2 closest = Box2DConverter::toPixels(b2Shape_GetClosestPoint(part, center), scale);
            const float distance = math::Vec2::distance(closest, options.center);
            if (!b2Shape_IsSensor(part) && (!nearest || distance < *nearest)) {
                nearest = distance;
                point = closest;
            }
        }

        if (nearest) {
            hits.push_back({body, point, {}});
            distances.push_back(*nearest);
        }
    }

    // Only solid parts of the categories of the blast shield the bodies behind them, since rays pass sensors.
    std::vector<Hit> pushed;
    for (std::size_t index = 0; index < hits.size(); ++index) {
        Hit& hit = hits[index];
        if (options.occlusion) {
            const std::optional<RaycastHit2D> blocker = world.raycast(math::Ray2D::between(options.center, hit.point), {.mask = options.mask});
            if (blocker && !(blocker->body == hit.body)) {
                continue;
            }
        }

        // A center inside the body pushes from its center of mass, and a center right on it pushes up.
        math::Vec2 direction = hit.point - options.center;
        if (direction.isZero()) {
            direction = Box2DConverter::toPixels(b2Body_GetWorldCenter(b2LoadBodyId(hit.body.getId())), scale) - options.center;
        }

        if (direction.isZero()) {
            direction = {0.0F, -1.0F};
        }

        hit.impulse = direction.getNormalized() * (options.impulse * scaleAt(options, distances[index]));
        hit.body.applyImpulse(hit.impulse, hit.point);
        pushed.push_back(hit);
    }

    return pushed;
}

} // namespace haylen::physics2d
