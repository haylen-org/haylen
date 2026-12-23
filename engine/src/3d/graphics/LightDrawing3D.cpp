#include "3d/graphics/LightDrawing3D.hpp"

#include <array>
#include <cmath>
#include <cstddef>

namespace haylen::graphics3d {

void LightDrawing3D::draw(DebugDraw3D& target, const RenderWorld3D::LightOptions& light, math::Color color, const DebugDraw3D::Style& style) {
    switch (light.type) {
    case RenderWorld3D::LightType::Directional:
        drawSun(target, light, color, style);
        break;
    case RenderWorld3D::LightType::Point:
        target.drawSphere(light.position, kMark, color, style);
        target.drawSphere(light.position, light.range, color, style);
        break;
    case RenderWorld3D::LightType::Spot:
        drawCone(target, light, color, style);
        break;
    case RenderWorld3D::LightType::Rectangle:
        drawRectangle(target, light, color, style);
        break;
    case RenderWorld3D::LightType::Ambient:
        target.drawSphere(light.position, kMark, color, style);
        break;
    case RenderWorld3D::LightType::Hemisphere:
        target.drawSphere(light.position, kMark, color, style);
        target.drawArrow(light.position, light.position + light.direction * kArrow, color, style);
        break;
    }
}

// The rays of a sun are parallel, so one arrow leaves the middle of the disk and one each quarter of its edge.
void LightDrawing3D::drawSun(DebugDraw3D& target, const RenderWorld3D::LightOptions& light, math::Color color, const DebugDraw3D::Style& style) {
    const math::Vec3 side = getAcross(light.direction) * kMark;
    const math::Vec3 other = math::Vec3::cross(light.direction, side);
    const math::Vec3 ray = light.direction * kArrow;
    target.drawCircle(light.position, light.direction, kMark, color, style);
    for (const math::Vec3 offset : {math::Vec3{}, side, -side, other, -other}) {
        const math::Vec3 from = light.position + offset;
        target.drawArrow(from, from + ray, color, style);
    }
}

// The cone ends in the sphere of its range, so its rim lies at the cosine of its angle along the direction and at its sine around it.
void LightDrawing3D::drawCone(DebugDraw3D& target, const RenderWorld3D::LightOptions& light, math::Color color, const DebugDraw3D::Style& style) {
    const float along = light.range * std::cos(light.outerConeAngle);
    const float radius = light.range * std::sin(light.outerConeAngle);
    const math::Vec3 middle = light.position + light.direction * along;
    const math::Vec3 side = getAcross(light.direction) * radius;
    const math::Vec3 other = math::Vec3::cross(light.direction, side);
    target.drawCircle(middle, light.direction, radius, color, style);
    for (const math::Vec3 offset : {side, -side, other, -other}) {
        target.drawLine(light.position, middle + offset, color, style);
    }

    if (light.innerConeAngle > 0.0F) {
        target.drawCircle(light.position + light.direction * (light.range * std::cos(light.innerConeAngle)), light.direction, light.range * std::sin(light.innerConeAngle), color, style);
    }
}

void LightDrawing3D::drawRectangle(DebugDraw3D& target, const RenderWorld3D::LightOptions& light, math::Color color, const DebugDraw3D::Style& style) {
    const math::Vec3 wide = light.widthAxis * (light.size.x * 0.5F);
    const math::Vec3 tall = math::Vec3::cross(light.widthAxis, light.direction) * (light.size.y * 0.5F);
    const std::array<math::Vec3, 4> corners{light.position - wide - tall, light.position + wide - tall, light.position + wide + tall, light.position - wide + tall};
    for (std::size_t corner = 0; corner < corners.size(); ++corner) {
        target.drawLine(corners[corner], corners[(corner + 1) % corners.size()], color, style);
    }

    target.drawArrow(light.position, light.position + light.direction * kArrow, color, style);
}

math::Vec3 LightDrawing3D::getAcross(math::Vec3 direction) {
    const math::Vec3 other = std::fabs(direction.y) < 0.9F ? math::Vec3::up() : math::Vec3::right();
    return math::Vec3::cross(direction, other).getNormalized();
}

} // namespace haylen::graphics3d
