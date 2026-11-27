#include "2d/physics/DebugDraw.hpp"

#include <cstdint>
#include <vector>

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "platform/BoundaryGuard.hpp"

namespace haylen::physics2d {

void DebugDraw::draw(b2WorldId world) {
    lineWidth = kLineWidth * renderer.getCanvasUnitSize();
    b2DebugDraw callbacks = b2DefaultDebugDraw();
    callbacks.context = this;
    callbacks.drawShapes = true;
    callbacks.drawJoints = true;
    callbacks.drawContacts = true;
    callbacks.DrawPolygonFcn = &drawPolygon;
    callbacks.DrawSolidPolygonFcn = &drawSolidPolygon;
    callbacks.DrawCircleFcn = &drawCircle;
    callbacks.DrawSolidCircleFcn = &drawSolidCircle;
    callbacks.DrawSolidCapsuleFcn = &drawSolidCapsule;
    callbacks.DrawLineFcn = &drawLine;
    callbacks.DrawPointFcn = &drawPoint;
    b2World_Draw(world, &callbacks);
}

math::Color DebugDraw::toColor(b2HexColor color) noexcept {
    const auto value = static_cast<std::uint32_t>(color);
    return math::Color::fromHex((value << 8U) | 0xCCU);
}

math::Vec2 DebugDraw::toPixels(b2Vec2 value) const noexcept {
    return {value.x * scale, value.y * scale};
}

void DebugDraw::drawPolygon(b2Transform transform, const b2Vec2* vertices, int count, b2HexColor color, void* context) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [&] {
        const auto& self = *static_cast<DebugDraw*>(context);
        std::vector<math::Vec2> points;
        for (int index = 0; index < count; ++index) {
            points.push_back(self.toPixels(b2TransformPoint(transform, vertices[index])));
        }

        self.renderer.drawPolyline(points, self.lineWidth, toColor(color), true, self.order);
    });
    // clang-format on
}

void DebugDraw::drawSolidPolygon(b2Transform transform, const b2Vec2* vertices, int count, float, b2HexColor color, void* context) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [&] {
        const auto& self = *static_cast<DebugDraw*>(context);
        std::vector<math::Vec2> points;
        for (int index = 0; index < count; ++index) {
            points.push_back(self.toPixels(b2TransformPoint(transform, vertices[index])));
        }

        self.renderer.drawPolyline(points, self.lineWidth, toColor(color), true, self.order);
    });
    // clang-format on
}

void DebugDraw::drawCircle(b2Vec2 center, float radius, b2HexColor color, void* context) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [&] {
        const auto& self = *static_cast<DebugDraw*>(context);
        self.renderer.drawRing(self.toPixels(center), radius * self.scale, self.lineWidth, toColor(color), self.order);
    });
    // clang-format on
}

void DebugDraw::drawSolidCircle(b2Transform transform, b2Vec2 center, float radius, b2HexColor color, void* context) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [&] {
        const auto& self = *static_cast<DebugDraw*>(context);
        self.renderer.drawRing(self.toPixels(b2TransformPoint(transform, center)), radius * self.scale, self.lineWidth, toColor(color), self.order);
    });
    // clang-format on
}

void DebugDraw::drawSolidCapsule(b2Vec2 first, b2Vec2 second, float radius, b2HexColor color, void* context) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [&] {
        const auto& self = *static_cast<DebugDraw*>(context);
        self.renderer.drawRing(self.toPixels(first), radius * self.scale, self.lineWidth, toColor(color), self.order);
        self.renderer.drawRing(self.toPixels(second), radius * self.scale, self.lineWidth, toColor(color), self.order);
        self.renderer.drawLine(self.toPixels(first), self.toPixels(second), self.lineWidth, toColor(color), self.order);
    });
    // clang-format on
}

void DebugDraw::drawLine(b2Vec2 first, b2Vec2 second, b2HexColor color, void* context) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [&] {
        const auto& self = *static_cast<DebugDraw*>(context);
        self.renderer.drawLine(self.toPixels(first), self.toPixels(second), self.lineWidth, toColor(color), self.order);
    });
    // clang-format on
}

void DebugDraw::drawPoint(b2Vec2 point, float size, b2HexColor color, void* context) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [&] {
        const auto& self = *static_cast<DebugDraw*>(context);
        self.renderer.drawCircle(self.toPixels(point), size * 0.5F, toColor(color), self.order);
    });
    // clang-format on
}

} // namespace haylen::physics2d
