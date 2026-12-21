#include "haylen/2d/navigation/SteeringAgent2D.hpp"

#include <algorithm>
#include <optional>

#include "haylen/math/Ray2D.hpp"
#include "haylen/math/RayHit2D.hpp"
#include "haylen/math/Raycast2D.hpp"

namespace haylen::navigation2d {

math::Vec2 SteeringAgent2D::seek(math::Vec2 target) const {
    const math::Vec2 offset = target - position;
    if (offset.isZero()) {
        return -velocity;
    }

    return offset.getNormalized() * maxSpeed - velocity;
}

math::Vec2 SteeringAgent2D::flee(math::Vec2 threat) const {
    const math::Vec2 away = position - threat;
    if (away.isZero()) {
        return -velocity;
    }

    return away.getNormalized() * maxSpeed - velocity;
}

math::Vec2 SteeringAgent2D::arrive(math::Vec2 target, float slowingRadius) const noexcept {
    const math::Vec2 offset = target - position;
    const float remaining = offset.getLength();
    if (remaining <= 0.0F) {
        return -velocity;
    }

    const float speed = slowingRadius > 0.0F ? maxSpeed * std::min(remaining / slowingRadius, 1.0F) : maxSpeed;
    return offset / remaining * speed - velocity;
}

math::Vec2 SteeringAgent2D::separation(std::span<const math::Vec2> neighbors, float radius) const noexcept {
    math::Vec2 force;
    for (const math::Vec2 neighbor : neighbors) {
        const math::Vec2 away = position - neighbor;
        const float gap = away.getLength();
        if (gap > 0.0F && gap < radius) {
            force += away / gap * (1.0F - gap / radius) * maxSpeed;
        }
    }

    return force;
}

math::Vec2 SteeringAgent2D::alignment(std::span<const math::Vec2> neighborVelocities) const {
    math::Vec2 heading;
    for (const math::Vec2 neighbor : neighborVelocities) {
        heading += neighbor;
    }

    if (heading.isZero()) {
        return {};
    }

    return heading.getNormalized() * maxSpeed - velocity;
}

math::Vec2 SteeringAgent2D::cohesion(std::span<const math::Vec2> neighborPositions) const {
    if (neighborPositions.empty()) {
        return {};
    }

    math::Vec2 center;
    for (const math::Vec2 neighbor : neighborPositions) {
        center += neighbor;
    }

    return seek(center / static_cast<float>(neighborPositions.size()));
}

math::Vec2 SteeringAgent2D::avoid(std::span<const math::Circle2D> obstacles, float lookAhead) const {
    if (velocity.isZero() || lookAhead <= 0.0F) {
        return {};
    }

    const math::Vec2 heading = velocity.getNormalized();

    // The closest circle the path ahead enters is the threat, and the push points from its center across the heading.
    const math::Ray2D ahead{position, heading, lookAhead};
    const math::Circle2D* threat = nullptr;
    float closest = lookAhead;
    for (const math::Circle2D& obstacle : obstacles) {
        const std::optional<math::RayHit2D> hit = math::Raycast2D::circle(ahead, obstacle);
        if (hit && hit->distance <= closest) {
            closest = hit->distance;
            threat = &obstacle;
        }
    }

    if (threat == nullptr) {
        return {};
    }

    const math::Vec2 offset = position - threat->center;
    math::Vec2 side = offset - heading * math::Vec2::dot(offset, heading);
    if (side.isZero()) {
        side = heading.getPerpendicular();
    }

    return side.getNormalized() * (maxSpeed * (1.0F - closest / lookAhead));
}

void SteeringAgent2D::apply(math::Vec2 force, float deltaSeconds) noexcept {
    velocity = (velocity + force.clampedLength(maxForce * deltaSeconds)).clampedLength(maxSpeed);
    position += velocity * deltaSeconds;
}

} // namespace haylen::navigation2d
