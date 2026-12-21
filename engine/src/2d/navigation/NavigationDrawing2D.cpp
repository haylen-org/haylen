#include "2d/navigation/NavigationDrawing2D.hpp"

#include <cstddef>

namespace haylen::navigation2d {

void NavigationDrawing2D::drawLine(const debug::DebugDrawClient& target, math::Vec2 from, math::Vec2 to, float thickness, math::Color color) noexcept {
    target.drawLine({from.x, from.y, 0.0F}, {to.x, to.y, 0.0F}, thickness * target.getUnitSize(), color);
}

void NavigationDrawing2D::drawOutline(const debug::DebugDrawClient& target, std::span<const math::Vec2> points, float thickness, math::Color color) noexcept {
    for (std::size_t index = 0; index < points.size(); ++index) {
        drawLine(target, points[index], points[(index + 1) % points.size()], thickness, color);
    }
}

void NavigationDrawing2D::drawRing(const debug::DebugDrawClient& target, math::Vec2 center, float radius, float thickness, math::Color color) noexcept {
    target.drawRing({center.x, center.y, 0.0F}, radius, thickness * target.getUnitSize(), color);
}

void NavigationDrawing2D::drawArrow(const debug::DebugDrawClient& target, math::Vec2 from, math::Vec2 to, float thickness, math::Color color) noexcept {
    drawLine(target, from, to, thickness, color);
    const math::Vec2 along = to - from;
    const float length = along.getLength();
    if (length <= 0.0F) {
        return;
    }

    const math::Vec2 back = along / length * (kHead * thickness * target.getUnitSize());
    drawLine(target, to, to - back + back.getPerpendicular() * 0.5F, thickness, color);
    drawLine(target, to, to - back - back.getPerpendicular() * 0.5F, thickness, color);
}

} // namespace haylen::navigation2d
