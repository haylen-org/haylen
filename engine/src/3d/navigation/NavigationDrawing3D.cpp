#include "3d/navigation/NavigationDrawing3D.hpp"

#include <array>
#include <cmath>

#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::navigation3d {

math::Color NavigationDrawing3D::getAreaColor(std::uint8_t area) noexcept {
    if (area <= 1) {
        return math::Color::fromRgba8(90, 150, 230, 160);
    }

    const float hue = math::Math::kTau * static_cast<float>(area % 8U) / 8.0F;
    return math::Color::fromHsv(hue, 0.6F, 0.95F, 0.7F);
}

void NavigationDrawing3D::drawGroundCircle(const debug::DebugDrawClient& target, math::Vec3 center, float radius, float thickness, math::Color color) noexcept {
    std::array<HaylenVec3, kCirclePoints> points{};
    for (std::size_t index = 0; index < kCirclePoints; ++index) {
        const float angle = math::Math::kTau * static_cast<float>(index) / static_cast<float>(kCirclePoints - 1);
        points[index] = core::ContractValues::toC(center + math::Vec3{math::Math::cos(angle) * radius, 0.0F, math::Math::sin(angle) * radius});
    }

    target.drawPolyline(points, thickness, color);
}

void NavigationDrawing3D::drawCylinder(const debug::DebugDrawClient& target, math::Vec3 base, float radius, float height, float thickness, math::Color color) noexcept {
    const math::Vec3 top = base + math::Vec3{0.0F, height, 0.0F};
    drawGroundCircle(target, base, radius, thickness, color);
    drawGroundCircle(target, top, radius, thickness, color);
    for (const math::Vec3 side : {math::Vec3{radius, 0.0F, 0.0F}, math::Vec3{-radius, 0.0F, 0.0F}, math::Vec3{0.0F, 0.0F, radius}, math::Vec3{0.0F, 0.0F, -radius}}) {
        target.drawLine(base + side, top + side, thickness, color);
    }
}

void NavigationDrawing3D::drawBox(const debug::DebugDrawClient& target, math::Vec3 center, math::Vec3 halfExtents, float yaw, float thickness, math::Color color) noexcept {
    const float cosine = math::Math::cos(yaw);
    const float sine = math::Math::sin(yaw);
    std::array<math::Vec3, 8> corners{};
    for (std::size_t index = 0; index < corners.size(); ++index) {
        const float x = (index & 1U) != 0 ? halfExtents.x : -halfExtents.x;
        const float y = (index & 2U) != 0 ? halfExtents.y : -halfExtents.y;
        const float z = (index & 4U) != 0 ? halfExtents.z : -halfExtents.z;
        corners[index] = center + math::Vec3{x * cosine + z * sine, y, z * cosine - x * sine};
    }

    // Each corner joins the corners that differ from it along one axis, so every edge draws once.
    for (std::size_t index = 0; index < corners.size(); ++index) {
        for (const std::size_t axis : {1U, 2U, 4U}) {
            if ((index & axis) == 0) {
                target.drawLine(corners[index], corners[index | axis], thickness, color);
            }
        }
    }
}

void NavigationDrawing3D::drawArc(const debug::DebugDrawClient& target, math::Vec3 from, math::Vec3 to, float height, bool head, float thickness, math::Color color) noexcept {
    std::array<HaylenVec3, kArcPoints> points{};
    for (std::size_t index = 0; index < kArcPoints; ++index) {
        const float t = static_cast<float>(index) / static_cast<float>(kArcPoints - 1);
        const float rise = 4.0F * height * t * (1.0F - t);
        points[index] = core::ContractValues::toC(from + (to - from) * t + math::Vec3{0.0F, rise, 0.0F});
    }

    target.drawPolyline(points, thickness, color);
    if (!head) {
        return;
    }

    const math::Vec3 last = core::ContractValues::fromC(points[kArcPoints - 2]);
    const math::Vec3 along = to - last;
    const float length = along.getLength();
    if (!(length > 0.0F)) {
        return;
    }

    const math::Vec3 direction = along / length;
    const math::Vec3 helper = std::fabs(direction.y) < 0.9F ? math::Vec3::up() : math::Vec3::right();
    const math::Vec3 side = math::Vec3::cross(helper, direction);
    const math::Vec3 across = side / side.getLength();
    const math::Vec3 back = to - direction * kHead;
    target.drawLine(to, back + across * (kHead * 0.5F), thickness, color);
    target.drawLine(to, back - across * (kHead * 0.5F), thickness, color);
}

} // namespace haylen::navigation3d
