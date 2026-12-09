#include "haylen/graphics/GizmoDrag.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <tuple>

#include "haylen/math/Math.hpp"

namespace haylen::graphics {

// A ring that faces the ray enough turns by the angle of the ray around its center on its plane. A ring seen from its edge turns by the travel of the ray along the tangent of the point of the ring nearest to it, on the plane through the center that faces the ray, one radian for each radius of travel.
void GizmoDrag::Turn::begin(const GizmoView& view, math::Vec3 middle, math::Vec3 ringAxis, float ringRadius, const math::Ray3D& ray, bool steered) {
    center = middle;
    axis = ringAxis;
    std::tie(first, second) = getRingBasis(ringAxis);
    radius = ringRadius;
    still = kStillReach * view.getUnitLength(middle);
    angle = 0.0F;
    alongRing = steered || std::abs(math::Vec3::dot(ray.direction, ringAxis)) < kEdgeFacing;
    if (!alongRing) {
        const std::optional<math::Vec3> point = cast(ray, axis, center);
        const std::optional<float> start = point ? getAngle(*point) : std::nullopt;
        if (start) {
            last = *start;
            return;
        }

        alongRing = true;
    }

    // A ring seen from its edge passes under the pointer twice, in front and behind, and the person grabs the part in front, so of the points within reach of the ray the nearest to the eye wins.
    facing = -ray.direction;
    grab = cast(ray, facing, center).value_or(center);
    float nearest = std::numeric_limits<float>::infinity();
    float nearestDepth = std::numeric_limits<float>::infinity();
    math::Vec3 radial = first;
    for (std::size_t sample = 0; sample < kRingSamples; ++sample) {
        const float turn = math::Math::kTau * static_cast<float>(sample) / static_cast<float>(kRingSamples);
        const math::Vec3 here = getRingPoint(center, first, second, radius, turn);
        const math::Vec3 offset = here - ray.origin;
        const float depth = math::Vec3::dot(offset, ray.direction);
        const float distance = (offset - ray.direction * depth).getLength();
        const bool closer = distance < nearest - still;
        const bool tiedInFront = distance <= nearest + still && depth < nearestDepth;
        if (closer || tiedInFront) {
            nearest = std::min(nearest, distance);
            nearestDepth = depth;
            radial = (here - center) / radius;
        }
    }

    tangent = math::Vec3::cross(axis, radial);
}

float GizmoDrag::Turn::follow(const math::Ray3D& ray) noexcept {
    if (alongRing) {
        const std::optional<math::Vec3> point = cast(ray, facing, center);
        if (point) {
            angle = math::Vec3::dot(*point - grab, tangent) / radius;
        }
        return angle;
    }

    const std::optional<math::Vec3> point = cast(ray, axis, center);
    const std::optional<float> now = point ? getAngle(*point) : std::nullopt;
    if (!now) {
        return angle;
    }

    // The change since the last ray wraps into half a turn either way, so the angle keeps counting past a whole turn.
    float change = *now - last;
    change -= math::Math::kTau * std::round(change / math::Math::kTau);
    last = *now;
    angle += change;
    return angle;
}

std::optional<float> GizmoDrag::Turn::getAngle(math::Vec3 point) const noexcept {
    const math::Vec3 offset = point - center;
    const float along = math::Vec3::dot(offset, first);
    const float across = math::Vec3::dot(offset, second);
    if (along * along + across * across < still * still) {
        return std::nullopt;
    }

    return std::atan2(across, along);
}

std::optional<math::Vec3> GizmoDrag::getAxisPlane(math::Vec3 axis, math::Vec3 direction) noexcept {
    const math::Vec3 facing = direction - axis * math::Vec3::dot(direction, axis);
    const float length = facing.getLength();
    if (length < 1.0e-3F) {
        return std::nullopt;
    }

    return facing / length;
}

std::optional<math::Vec3> GizmoDrag::cast(const math::Ray3D& ray, math::Vec3 normal, math::Vec3 through) noexcept {
    const float facing = math::Vec3::dot(ray.direction, normal);
    if (std::abs(facing) < 1.0e-6F) {
        return std::nullopt;
    }

    const float distance = math::Vec3::dot(through - ray.origin, normal) / facing;
    if (!(distance >= 0.0F) || !std::isfinite(distance)) {
        return std::nullopt;
    }

    return ray.at(distance);
}

std::optional<float> GizmoDrag::getAxisTravel(math::Vec3 origin, math::Vec3 axis, const math::Ray3D& from, const math::Ray3D& to) noexcept {
    const std::optional<math::Vec3> normal = getAxisPlane(axis, from.direction);
    if (!normal) {
        return std::nullopt;
    }

    const std::optional<math::Vec3> start = cast(from, *normal, origin);
    const std::optional<math::Vec3> end = cast(to, *normal, origin);
    if (!start || !end) {
        return std::nullopt;
    }

    return math::Vec3::dot(*end - *start, axis);
}

std::optional<math::Vec3> GizmoDrag::getPlaneTravel(math::Vec3 origin, math::Vec3 normal, const math::Ray3D& from, const math::Ray3D& to) noexcept {
    const std::optional<math::Vec3> start = cast(from, normal, origin);
    const std::optional<math::Vec3> end = cast(to, normal, origin);
    if (!start || !end) {
        return std::nullopt;
    }

    return *end - *start;
}

float GizmoDrag::getAxisOpacity(const GizmoView& view, math::Vec3 origin, math::Vec3 axis, float length) {
    const float unit = view.getUnitLength(origin);
    const std::optional<math::Vec2> start = view.project(origin);
    const std::optional<math::Vec2> end = view.project(origin + axis * length);
    if (unit <= 0.0F || !start || !end) {
        return 0.0F;
    }

    return fade(math::Vec2::distance(*start, *end) * unit / length);
}

float GizmoDrag::getPlaneOpacity(const GizmoView& view, math::Vec3 origin, math::Vec3 first, math::Vec3 second, float length) {
    const float unit = view.getUnitLength(origin);
    const std::optional<math::Vec2> center = view.project(origin);
    const std::optional<math::Vec2> along = view.project(origin + first * length);
    const std::optional<math::Vec2> across = view.project(origin + second * length);
    if (unit <= 0.0F || !center || !along || !across) {
        return 0.0F;
    }

    const float area = std::abs(math::Vec2::cross(*along - *center, *across - *center)) * unit * unit;
    return fade(area / (length * length));
}

std::optional<float> GizmoDrag::getSegmentDistance(const GizmoView& view, const math::Ray3D& ray, math::Vec3 from, math::Vec3 to) {
    const auto [onRay, onSegment] = getClosestPoints(ray, from, to);
    const float unit = view.getUnitLength(onSegment);
    if (unit <= 0.0F) {
        return std::nullopt;
    }

    return math::Vec3::distance(onRay, onSegment) / unit;
}

std::optional<float> GizmoDrag::getPointDistance(const GizmoView& view, const math::Ray3D& ray, math::Vec3 point) {
    return getSegmentDistance(view, ray, point, point);
}

std::optional<float> GizmoDrag::getRingDistance(const GizmoView& view, const math::Ray3D& ray, math::Vec3 center, math::Vec3 axis, float radius) {
    const auto [first, second] = getRingBasis(axis);
    std::optional<float> nearest;
    math::Vec3 previous = getRingPoint(center, first, second, radius, 0.0F);
    for (std::size_t sample = 1; sample <= kRingSamples; ++sample) {
        const float turn = math::Math::kTau * static_cast<float>(sample) / static_cast<float>(kRingSamples);
        const math::Vec3 here = getRingPoint(center, first, second, radius, turn);
        const std::optional<float> distance = getSegmentDistance(view, ray, previous, here);
        if (distance) {
            nearest = std::min(nearest.value_or(*distance), *distance);
        }

        previous = here;
    }

    return nearest;
}

std::optional<math::Vec2> GizmoDrag::getRingGrabPoint(const GizmoView& view, math::Vec3 center, math::Vec3 axis, float radius) {
    const auto [first, second] = getRingBasis(axis);
    std::optional<math::Vec2> lowest;
    for (std::size_t sample = 0; sample < kRingSamples; ++sample) {
        const float turn = math::Math::kTau * static_cast<float>(sample) / static_cast<float>(kRingSamples);
        const std::optional<math::Vec2> here = view.project(getRingPoint(center, first, second, radius, turn));
        if (here && (!lowest || here->y > lowest->y)) {
            lowest = here;
        }
    }

    return lowest;
}

float GizmoDrag::snap(float value, float step) noexcept {
    if (step <= 0.0F) {
        return value;
    }

    return std::round(value / step) * step;
}

// The first direction takes the axis of the world farthest from the axis, so it never runs along it.
std::pair<math::Vec3, math::Vec3> GizmoDrag::getRingBasis(math::Vec3 axis) noexcept {
    const math::Vec3 helper = std::abs(axis.x) < 0.9F ? math::Vec3{1.0F, 0.0F, 0.0F} : math::Vec3{0.0F, 1.0F, 0.0F};
    const math::Vec3 first = math::Vec3::cross(helper, axis);
    const math::Vec3 unit = first / first.getLength();
    return {unit, math::Vec3::cross(axis, unit)};
}

// The closest points of a line through the ray and the segment, with the ray kept from its origin on and the segment between its ends, and a segment without length treated as a point.
std::pair<math::Vec3, math::Vec3> GizmoDrag::getClosestPoints(const math::Ray3D& ray, math::Vec3 from, math::Vec3 to) noexcept {
    const math::Vec3 along = to - from;
    const math::Vec3 offset = ray.origin - from;
    const float lengthSquared = math::Vec3::dot(along, along);
    const float rayOffset = math::Vec3::dot(ray.direction, offset);
    if (lengthSquared <= 1.0e-12F) {
        return {ray.at(std::max(-rayOffset, 0.0F)), from};
    }

    const float facing = math::Vec3::dot(ray.direction, along);
    const float segmentOffset = math::Vec3::dot(along, offset);
    const float denominator = lengthSquared - facing * facing;
    float onRay = denominator > 1.0e-12F ? std::max((facing * segmentOffset - rayOffset * lengthSquared) / denominator, 0.0F) : 0.0F;
    float onSegment = (facing * onRay + segmentOffset) / lengthSquared;
    if (onSegment < 0.0F) {
        onSegment = 0.0F;
        onRay = std::max(-rayOffset, 0.0F);
    } else if (onSegment > 1.0F) {
        onSegment = 1.0F;
        onRay = std::max(facing - rayOffset, 0.0F);
    }

    return {ray.at(onRay), from + along * onSegment};
}

float GizmoDrag::fade(float share) noexcept {
    return math::Math::saturate((share - kHiddenShare) / (kFadeShare - kHiddenShare));
}

math::Vec3 GizmoDrag::getRingPoint(math::Vec3 center, math::Vec3 first, math::Vec3 second, float radius, float turn) noexcept {
    return center + (first * std::cos(turn) + second * std::sin(turn)) * radius;
}

} // namespace haylen::graphics
