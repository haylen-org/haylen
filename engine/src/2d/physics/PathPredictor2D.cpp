#include "haylen/2d/physics/PathPredictor2D.hpp"

#include <cmath>
#include <stdexcept>
#include <string>

#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/PhysicsQueryFilter2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/math/Ray2D.hpp"

namespace haylen::physics2d {

PathPredictor2D::Path PathPredictor2D::predict(PhysicsWorld2D& world, math::Vec2 position, math::Vec2 velocity, const Options& options) {
    if (!(options.step > 0.0F) || options.steps < 1 || options.steps > kMaxSteps || !(options.radius >= 0.0F) || !(options.linearDamping >= 0.0F)) {
        throw std::invalid_argument("A path prediction needs a positive step, from 1 to " + std::to_string(kMaxSteps) + " steps, and a radius and damping of zero or more.");
    }

    if (!position.isFinite() || !velocity.isFinite() || !std::isfinite(options.step) || !std::isfinite(options.gravityScale)) {
        throw std::invalid_argument("A path prediction needs a position, a velocity, a step and a gravity scale of finite numbers.");
    }

    const int subSteps = world.getSubSteps();
    const float subStep = options.step / static_cast<float>(subSteps);
    const math::Vec2 gravity = world.getGravity() * (options.gravityScale * subStep);
    const float damping = 1.0F / (1.0F + subStep * options.linearDamping);
    const float maxLinearSpeed = world.getMaxLinearSpeed();

    // A ray sweeps a point, and a radius sweeps a circle of that radius.
    const std::optional<CollisionShape2D> circle = options.radius > 0.0F ? std::optional<CollisionShape2D>(CollisionShape2D::Circle{options.radius}) : std::nullopt;
    const PhysicsQueryFilter2D filter{.mask = options.mask, .sensors = options.sensors, .ignore = options.ignore};
    Path path;
    path.points.reserve(static_cast<std::size_t>(options.steps) + 1);
    path.points.push_back(position);

    for (int step = 0; step < options.steps; ++step) {
        // The solver adds gravity to the damped velocity and then moves the body, once per sub-step.
        const math::Vec2 start = position;

        for (int sub = 0; sub < subSteps; ++sub) {
            velocity = (gravity + velocity * damping).clampedLength(maxLinearSpeed);
            position += velocity * subStep;
        }

        path.hit = circle ? world.castShape(*circle, {.position = start}, position - start, filter) : world.raycast(math::Ray2D::between(start, position), filter);
        if (path.hit) {
            path.points.push_back(circle ? start + (position - start) * path.hit->hit.fraction : path.hit->hit.point);
            return path;
        }

        path.points.push_back(position);
    }

    return path;
}

} // namespace haylen::physics2d
