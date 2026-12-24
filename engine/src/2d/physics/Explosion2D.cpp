#include "haylen/2d/physics/Explosion2D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <stdexcept>

#include "2d/physics/QueryValidator2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/2d/physics/Simulation2D.hpp"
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

void Explosion2D::validate(const PhysicsWorld2D& world, const Options& options) {
    if (!(options.radius > 0.0F) || !std::isfinite(options.radius) || !std::isfinite(options.impulse)) {
        throw std::invalid_argument("An explosion needs a positive and finite radius and a finite impulse.");
    }

    QueryValidator2D::checkCircle({options.center, options.radius}, world.getPixelsPerMeter());
}

std::vector<Explosion2D::Hit> Explosion2D::apply(PhysicsWorld2D& world, const Options& options) {
    validate(world, options);

    // Every dynamic body keeps the point of its solid parts closest to the center.
    const Simulation2D& simulation = world.getSimulation();
    std::vector<Hit> hits;
    std::vector<float> distances;
    std::vector<Body2D> bodies;
    world.queryCircle({options.center, options.radius}, bodies, {.mask = options.mask});
    for (const Body2D& body : bodies) {
        if (body.getType() != Body2D::Type::Dynamic) {
            continue;
        }

        const std::optional<math::Vec2> point = simulation.getClosestPoint(body.getId(), options.center);
        if (point) {
            hits.push_back({body, *point, {}});
            distances.push_back(math::Vec2::distance(*point, options.center));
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
            direction = hit.body.getWorldCenter() - options.center;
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
