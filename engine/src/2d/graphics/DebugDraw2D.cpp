#include "haylen/2d/graphics/DebugDraw2D.hpp"

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/platform/BoundaryGuard.hpp"
#include "haylen/text/Style.hpp"

namespace haylen::graphics2d {

DebugDraw2D::DebugDraw2D(Renderer2D& drawing, text::FontFamily& labels, const DrawOrder2D& drawOrder) : renderer(drawing), family(labels), order(drawOrder), destination(findDestination(drawing)), unitSize(drawing.getCanvasUnitSize()) {}

debug::DrawingDestination DebugDraw2D::findDestination(const Renderer2D& renderer) {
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

// The functions of a debug drawing answer nothing, so a refusal goes to the log once instead of to the code that draws.
template <std::invocable Draw> void DebugDraw2D::run(std::string_view entry, const Draw& draw) noexcept {
    if (refused) {
        return;
    }

    // clang-format off
    refused = platform::BoundaryGuard::run(entry, true, [&draw] {
        draw();
        return false;
    });
    // clang-format on
}

void DebugDraw2D::drawLine(math::Vec3 from, math::Vec3 to, float thickness, math::Color color) noexcept {
    run(__func__, [&] { renderer.drawLine({from.x, from.y}, {to.x, to.y}, thickness, color, order); });
}

void DebugDraw2D::drawPolyline(std::span<const HaylenVec3> points, float thickness, math::Color color) noexcept {
    run(__func__, [&] { drawPoints(points, false, thickness, color); });
}

void DebugDraw2D::drawOutline(std::span<const HaylenVec3> points, float thickness, math::Color color) noexcept {
    run(__func__, [&] { drawPoints(points, true, thickness, color); });
}

void DebugDraw2D::drawPoints(std::span<const HaylenVec3> points, bool closed, float thickness, math::Color color) {
    flat.clear();
    for (const HaylenVec3& point : points) {
        flat.emplace_back(point.x, point.y);
    }

    renderer.drawPolyline(flat, thickness, color, closed, order);
}

void DebugDraw2D::drawCircle(math::Vec3 center, float radius, math::Color color) noexcept {
    run(__func__, [&] { renderer.drawCircle({center.x, center.y}, radius, color, order); });
}

void DebugDraw2D::drawRing(math::Vec3 center, float radius, float thickness, math::Color color) noexcept {
    run(__func__, [&] { renderer.drawRing({center.x, center.y}, radius, thickness, color, order); });
}

void DebugDraw2D::drawArc(math::Vec3 center, float radius, float thickness, float startAngle, float endAngle, math::Color color) noexcept {
    run(__func__, [&] { renderer.drawArc({center.x, center.y}, radius, thickness, startAngle, endAngle, color, order); });
}

void DebugDraw2D::drawText(math::Vec3 position, std::string_view text, float size, math::Color color) noexcept {
    run(__func__, [&] { renderer.drawText(family, text, {position.x, position.y}, {.size = size, .color = color, .anchor = {0.5F, 1.0F}}, order); });
}

} // namespace haylen::graphics2d
