#include "haylen/2d/graphics/DebugDraw2D.hpp"

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/text/Style.hpp"

namespace haylen::graphics2d {

debug::DrawingDestination DebugDraw2D::getDestination() noexcept {
    switch (renderer.getCanvasKind()) {
    case Renderer2D::CanvasKind::Screen:
        return debug::DrawingDestination::Screen;
    case Renderer2D::CanvasKind::Target:
        return debug::DrawingDestination::Target;
    case Renderer2D::CanvasKind::World:
        break;
    }

    return debug::DrawingDestination::World;
}

float DebugDraw2D::getUnitSize() noexcept {
    return renderer.getCanvasUnitSize();
}

void DebugDraw2D::drawLine(math::Vec3 from, math::Vec3 to, float thickness, math::Color color) noexcept {
    renderer.drawLine({from.x, from.y}, {to.x, to.y}, thickness, color, order);
}

void DebugDraw2D::drawPolyline(std::span<const HaylenVec3> points, float thickness, math::Color color) noexcept {
    drawPoints(points, false, thickness, color);
}

void DebugDraw2D::drawOutline(std::span<const HaylenVec3> points, float thickness, math::Color color) noexcept {
    drawPoints(points, true, thickness, color);
}

void DebugDraw2D::drawPoints(std::span<const HaylenVec3> points, bool closed, float thickness, math::Color color) {
    flat.clear();
    for (const HaylenVec3& point : points) {
        flat.emplace_back(point.x, point.y);
    }

    renderer.drawPolyline(flat, thickness, color, closed, order);
}

void DebugDraw2D::drawCircle(math::Vec3 center, float radius, math::Color color) noexcept {
    renderer.drawCircle({center.x, center.y}, radius, color, order);
}

void DebugDraw2D::drawRing(math::Vec3 center, float radius, float thickness, math::Color color) noexcept {
    renderer.drawRing({center.x, center.y}, radius, thickness, color, order);
}

void DebugDraw2D::drawArc(math::Vec3 center, float radius, float thickness, float startAngle, float endAngle, math::Color color) noexcept {
    renderer.drawArc({center.x, center.y}, radius, thickness, startAngle, endAngle, color, order);
}

void DebugDraw2D::drawText(math::Vec3 position, std::string_view text, float size, math::Color color) noexcept {
    renderer.drawText(font, text, {position.x, position.y}, {.size = size, .color = color, .anchor = {0.5F, 1.0F}}, order);
}

} // namespace haylen::graphics2d
