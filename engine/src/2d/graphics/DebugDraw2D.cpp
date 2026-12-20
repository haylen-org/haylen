#include "haylen/2d/graphics/DebugDraw2D.hpp"

#include "haylen/2d/graphics/Renderer2D.hpp"

namespace haylen::graphics2d {

debug::DebugDraw::Destination DebugDraw2D::getDestination() const {
    switch (renderer.getCanvasKind()) {
    case Renderer2D::CanvasKind::Screen:
        return Destination::Screen;
    case Renderer2D::CanvasKind::Target:
        return Destination::Target;
    case Renderer2D::CanvasKind::World:
        break;
    }

    return Destination::World;
}

float DebugDraw2D::getUnitSize() const {
    return renderer.getCanvasUnitSize();
}

void DebugDraw2D::drawLine(math::Vec3 from, math::Vec3 to, float thickness, math::Color color) {
    renderer.drawLine({from.x, from.y}, {to.x, to.y}, thickness, color, order);
}

void DebugDraw2D::drawPolyline(std::span<const math::Vec3> points, bool closed, float thickness, math::Color color) {
    flat.clear();
    for (const math::Vec3 point : points) {
        flat.emplace_back(point.x, point.y);
    }

    renderer.drawPolyline(flat, thickness, color, closed, order);
}

void DebugDraw2D::drawCircle(math::Vec3 center, float radius, math::Color color) {
    renderer.drawCircle({center.x, center.y}, radius, color, order);
}

void DebugDraw2D::drawRing(math::Vec3 center, float radius, float thickness, math::Color color) {
    renderer.drawRing({center.x, center.y}, radius, thickness, color, order);
}

void DebugDraw2D::drawArc(math::Vec3 center, float radius, float thickness, float startAngle, float endAngle, math::Color color) {
    renderer.drawArc({center.x, center.y}, radius, thickness, startAngle, endAngle, color, order);
}

} // namespace haylen::graphics2d
