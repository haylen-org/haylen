#include "3d/graphics/SunShift3D.hpp"

#include <algorithm>
#include <cmath>

namespace haylen::graphics3d {

bool SunShift3D::Room::contains(const Room& other) const noexcept {
    return left <= other.left && right >= other.right && bottom <= other.bottom && top >= other.top;
}

std::optional<SunShift3D> SunShift3D::find(const Camera3D& camera, const math::Vec3& direction) noexcept {
    SunShift3D shift;
    shift.sun = direction;
    shift.right = camera.getRight();
    shift.up = camera.getUp();
    shift.facing = math::Vec3::dot(camera.getForward(), direction);
    if (std::abs(shift.facing) < kLeastFacing) {
        return std::nullopt;
    }

    return shift;
}

float SunShift3D::getDepth(const math::Vec2& place) const noexcept {
    return -(place.x * math::Vec3::dot(right, sun) + place.y * math::Vec3::dot(up, sun)) / facing;
}

SunShift3D::Room SunShift3D::measure(const ModelReach3D::Reach& reach, float scale, float turn) const noexcept {
    const ModelReach3D::Reach scaled{.radius = reach.radius * scale, .bottom = reach.bottom * scale, .top = reach.top * scale};
    const float half = (scaled.top - scaled.bottom) * 0.5F;
    const float middle = (scaled.top + scaled.bottom) * 0.5F;
    const float slack = (scaled.radius + half + std::abs(middle)) * std::sin(turn);
    const math::Vec2 across = measureAxis(right, scaled);
    const math::Vec2 along = measureAxis(up, scaled);
    return {.left = across.x - slack, .right = across.y + slack, .bottom = along.x - slack, .top = along.y + slack};
}

// Every point of a ray of the sun meets the plane at one place, whose share along an axis of the camera is the share of the point along what the axis keeps across the sun. The cylinder of the model reaches as far along it as its circle and its two ends do.
math::Vec2 SunShift3D::measureAxis(const math::Vec3& axis, const ModelReach3D::Reach& reach) const noexcept {
    const math::Vec3 across = axis - sun * math::Vec3::dot(axis, sun);
    const float around = reach.radius * math::Vec2{across.x, across.z}.getLength();
    const float low = reach.bottom * across.y;
    const float high = reach.top * across.y;
    return {std::min(low, high) - around, std::max(low, high) + around};
}

} // namespace haylen::graphics3d
