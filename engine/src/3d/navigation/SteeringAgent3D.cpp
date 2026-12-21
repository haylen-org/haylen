#include "haylen/3d/navigation/SteeringAgent3D.hpp"

#include <algorithm>
#include <optional>

#include "haylen/math/Geometry3D.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/RayHit3D.hpp"

namespace haylen::navigation3d {

math::Vec3 SteeringAgent3D::seek(math::Vec3 target) const {
    const math::Vec3 offset = target - position;
    if (offset.isZero()) {
        return -velocity;
    }

    return offset.getNormalized() * maxSpeed - velocity;
}

math::Vec3 SteeringAgent3D::flee(math::Vec3 threat) const {
    const math::Vec3 away = position - threat;
    if (away.isZero()) {
        return -velocity;
    }

    return away.getNormalized() * maxSpeed - velocity;
}

math::Vec3 SteeringAgent3D::arrive(math::Vec3 target, float slowingRadius) const noexcept {
    const math::Vec3 offset = target - position;
    const float remaining = offset.getLength();
    if (remaining <= 0.0F) {
        return -velocity;
    }

    const float speed = slowingRadius > 0.0F ? maxSpeed * std::min(remaining / slowingRadius, 1.0F) : maxSpeed;
    return offset / remaining * speed - velocity;
}

math::Vec3 SteeringAgent3D::separation(std::span<const math::Vec3> neighbors, float radius) const noexcept {
    math::Vec3 force;
    for (const math::Vec3 neighbor : neighbors) {
        const math::Vec3 away = position - neighbor;
        const float gap = away.getLength();
        if (gap > 0.0F && gap < radius) {
            force += away / gap * (1.0F - gap / radius) * maxSpeed;
        }
    }

    return force;
}

math::Vec3 SteeringAgent3D::alignment(std::span<const math::Vec3> neighborVelocities) const {
    math::Vec3 heading;
    for (const math::Vec3 neighbor : neighborVelocities) {
        heading += neighbor;
    }

    if (heading.isZero()) {
        return {};
    }

    return heading.getNormalized() * maxSpeed - velocity;
}

math::Vec3 SteeringAgent3D::cohesion(std::span<const math::Vec3> neighborPositions) const {
    if (neighborPositions.empty()) {
        return {};
    }

    math::Vec3 center;
    for (const math::Vec3 neighbor : neighborPositions) {
        center += neighbor;
    }

    return seek(center / static_cast<float>(neighborPositions.size()));
}

math::Vec3 SteeringAgent3D::avoid(std::span<const math::Sphere3D> obstacles, float lookAhead) const {
    if (velocity.isZero() || lookAhead <= 0.0F) {
        return {};
    }

    const math::Vec3 heading = velocity.getNormalized();

    // The closest sphere the path ahead enters is the threat, and the push points from its center across the heading.
    const math::Ray3D ahead{.origin = position, .direction = heading, .length = lookAhead};
    const math::Sphere3D* threat = nullptr;
    float closest = lookAhead;
    for (const math::Sphere3D& obstacle : obstacles) {
        const std::optional<math::RayHit3D> hit = math::Geometry3D::raycast(ahead, obstacle);
        if (hit && hit->distance <= closest) {
            closest = hit->distance;
            threat = &obstacle;
        }
    }

    if (threat == nullptr) {
        return {};
    }

    const math::Vec3 offset = position - threat->center;
    math::Vec3 side = offset - heading * math::Vec3::dot(offset, heading);
    if (side.isZero()) {
        side = math::Vec3::cross(heading, math::Vec3::up());
    }
    if (side.isZero()) {
        side = math::Vec3::right();
    }

    return side.getNormalized() * (maxSpeed * (1.0F - closest / lookAhead));
}

void SteeringAgent3D::apply(math::Vec3 force, float deltaSeconds) noexcept {
    velocity = clampLength(velocity + clampLength(force, maxForce * deltaSeconds), maxSpeed);
    position += velocity * deltaSeconds;
}

math::Vec3 SteeringAgent3D::clampLength(math::Vec3 vector, float length) noexcept {
    const float current = vector.getLength();
    if (current <= length || current <= 0.0F) {
        return vector;
    }

    return vector * (length / current);
}

} // namespace haylen::navigation3d
