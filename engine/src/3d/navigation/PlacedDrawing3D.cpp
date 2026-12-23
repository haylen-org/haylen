#include "3d/navigation/PlacedDrawing3D.hpp"

#include <cstddef>

namespace haylen::navigation3d {

debug::DrawingDestination PlacedDrawing3D::getDestination() noexcept {
    return target.getDestination();
}

float PlacedDrawing3D::getUnitSize() noexcept {
    return target.getUnitSize();
}

void PlacedDrawing3D::drawLine(math::Vec3 from, math::Vec3 to, float thickness, math::Color color) noexcept {
    target.drawLine(from + offset, to + offset, thickness, color);
}

// The points belong to the caller, so each side goes as a line of its own.
void PlacedDrawing3D::drawPolyline(std::span<const HaylenVec3> points, float thickness, math::Color color) noexcept {
    for (std::size_t index = 1; index < points.size(); ++index) {
        const HaylenVec3& from = points[index - 1];
        const HaylenVec3& to = points[index];
        drawLine({from.x, from.y, from.z}, {to.x, to.y, to.z}, thickness, color);
    }
}

void PlacedDrawing3D::drawOutline(std::span<const HaylenVec3> points, float thickness, math::Color color) noexcept {
    drawPolyline(points, thickness, color);
    if (points.size() > 2) {
        const HaylenVec3& from = points.back();
        const HaylenVec3& to = points.front();
        drawLine({from.x, from.y, from.z}, {to.x, to.y, to.z}, thickness, color);
    }
}

void PlacedDrawing3D::drawCircle(math::Vec3 center, float radius, math::Color color) noexcept {
    target.drawCircle(center + offset, radius, color);
}

void PlacedDrawing3D::drawRing(math::Vec3 center, float radius, float thickness, math::Color color) noexcept {
    target.drawRing(center + offset, radius, thickness, color);
}

void PlacedDrawing3D::drawArc(math::Vec3 center, float radius, float thickness, float startAngle, float endAngle, math::Color color) noexcept {
    target.drawArc(center + offset, radius, thickness, startAngle, endAngle, color);
}

void PlacedDrawing3D::drawText(math::Vec3 position, std::string_view text, float size, math::Color color) noexcept {
    target.drawText(position + offset, text, size, color);
}

void PlacedDrawing3D::setDepthTest(bool enabled) noexcept {
    target.setDepthTest(enabled);
}

} // namespace haylen::navigation3d
