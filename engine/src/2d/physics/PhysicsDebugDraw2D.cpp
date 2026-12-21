#include "2d/physics/PhysicsDebugDraw2D.hpp"

#include <cstdint>

#include "haylen/core/ContractValues.hpp"
#include "platform/BoundaryGuard.hpp"

namespace haylen::physics2d {

void PhysicsDebugDraw2D::draw(b2WorldId world) {
    lineWidth = kLineWidth * target.getUnitSize();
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

math::Color PhysicsDebugDraw2D::toColor(b2HexColor color) noexcept {
    const auto value = static_cast<std::uint32_t>(color);
    return math::Color::fromHex((value << 8U) | 0xCCU);
}

math::Vec3 PhysicsDebugDraw2D::toPixels(b2Vec2 value) const noexcept {
    return {value.x * scale, value.y * scale, 0.0F};
}

void PhysicsDebugDraw2D::drawOutline(b2Transform transform, const b2Vec2* vertices, int count, b2HexColor color) {
    points.clear();
    for (int index = 0; index < count; ++index) {
        points.push_back(core::ContractValues::toC(toPixels(b2TransformPoint(transform, vertices[index]))));
    }

    target.drawOutline(points, lineWidth, toColor(color));
}

void PhysicsDebugDraw2D::drawPolygon(b2Transform transform, const b2Vec2* vertices, int count, b2HexColor color, void* context) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [&] {
        static_cast<PhysicsDebugDraw2D*>(context)->drawOutline(transform, vertices, count, color);
    });
    // clang-format on
}

void PhysicsDebugDraw2D::drawSolidPolygon(b2Transform transform, const b2Vec2* vertices, int count, float, b2HexColor color, void* context) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [&] {
        static_cast<PhysicsDebugDraw2D*>(context)->drawOutline(transform, vertices, count, color);
    });
    // clang-format on
}

void PhysicsDebugDraw2D::drawCircle(b2Vec2 center, float radius, b2HexColor color, void* context) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [&] {
        const auto& self = *static_cast<const PhysicsDebugDraw2D*>(context);
        self.target.drawRing(self.toPixels(center), radius * self.scale, self.lineWidth, toColor(color));
    });
    // clang-format on
}

void PhysicsDebugDraw2D::drawSolidCircle(b2Transform transform, b2Vec2 center, float radius, b2HexColor color, void* context) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [&] {
        const auto& self = *static_cast<const PhysicsDebugDraw2D*>(context);
        self.target.drawRing(self.toPixels(b2TransformPoint(transform, center)), radius * self.scale, self.lineWidth, toColor(color));
    });
    // clang-format on
}

void PhysicsDebugDraw2D::drawSolidCapsule(b2Vec2 first, b2Vec2 second, float radius, b2HexColor color, void* context) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [&] {
        const auto& self = *static_cast<const PhysicsDebugDraw2D*>(context);
        self.target.drawRing(self.toPixels(first), radius * self.scale, self.lineWidth, toColor(color));
        self.target.drawRing(self.toPixels(second), radius * self.scale, self.lineWidth, toColor(color));
        self.target.drawLine(self.toPixels(first), self.toPixels(second), self.lineWidth, toColor(color));
    });
    // clang-format on
}

void PhysicsDebugDraw2D::drawLine(b2Vec2 first, b2Vec2 second, b2HexColor color, void* context) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [&] {
        const auto& self = *static_cast<const PhysicsDebugDraw2D*>(context);
        self.target.drawLine(self.toPixels(first), self.toPixels(second), self.lineWidth, toColor(color));
    });
    // clang-format on
}

void PhysicsDebugDraw2D::drawPoint(b2Vec2 point, float size, b2HexColor color, void* context) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [&] {
        const auto& self = *static_cast<const PhysicsDebugDraw2D*>(context);
        self.target.drawCircle(self.toPixels(point), size * 0.5F, toColor(color));
    });
    // clang-format on
}

} // namespace haylen::physics2d
