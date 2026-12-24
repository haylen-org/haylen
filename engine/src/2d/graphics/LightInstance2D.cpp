#include "2d/graphics/LightInstance2D.hpp"

#include <algorithm>
#include <cmath>

#include "2d/lighting/ShadowMap2D.hpp"

namespace haylen::graphics2d {

int LightInstance2D::getShadowTaps(lighting2d::Light2D::ShadowFilter filter) noexcept {
    switch (filter) {
    case lighting2d::Light2D::ShadowFilter::Pcf5:
        return 5;
    case lighting2d::Light2D::ShadowFilter::Pcf13:
        return 13;
    case lighting2d::Light2D::ShadowFilter::None:
        break;
    }

    return 1;
}

// Directional lights cover the view of the canvas, and the others a quad of their reach turned with them.
LightInstance2D LightInstance2D::make(const LightDraw2D& draw, const math::Rect2D& bounds) noexcept {
    const lighting2d::Light2D& light = draw.light;
    const bool directional = light.type == lighting2d::Light2D::Type::Directional;
    const math::Vec2 center = directional ? bounds.getCenter() : light.position;
    const math::Vec2 half = directional ? bounds.getSize() * 0.5F : light.scale * light.radius;
    const math::Vec2 direction = math::Vec2::fromAngle(light.rotation);
    const float energy = light.intensity * light.color.a;
    const float outer = std::cos(light.outerConeAngle);
    const float window = static_cast<float>(getShadowTaps(light.shadowFilter)) * (1.0F + light.shadowSmoothness);
    const int lowest = std::clamp(light.layerMin, lighting2d::Light2D::kLowestLayer, lighting2d::Light2D::kHighestLayer);
    const int highest = std::clamp(light.layerMax, lighting2d::Light2D::kLowestLayer, lighting2d::Light2D::kHighestLayer);
    return {
        .area = {center.x, center.y, half.x, half.y},
        .color = {light.color.r * energy, light.color.g * energy, light.color.b * energy, static_cast<float>(light.blend)},
        .shape = {static_cast<float>(light.type), lighting2d::ShadowMap2D::getRange(light), light.height, static_cast<float>(draw.shadowRow)},
        .cone = {direction.x, direction.y, std::max(std::cos(light.innerConeAngle), outer + lighting2d::Light2D::kConeEdge), outer},
        .origin = {light.position.x, light.position.y, static_cast<float>(light.itemMask), directional ? 0.0F : light.rotation},
        .range = {static_cast<float>(lowest), static_cast<float>(highest), window, 0.0F},
        .shadowColor = {light.shadowColor.r, light.shadowColor.g, light.shadowColor.b, light.shadowColor.a},
        .shadowMap = {static_cast<float>(lighting2d::ShadowMap2D::kResolution), lighting2d::ShadowMap2D::getBias(light, draw.axis), 0.0F, 0.0F},
        .shadowAxis = {draw.axis.acrossStart, draw.axis.acrossSpan, draw.axis.alongStart, draw.axis.alongSpan},
    };
}

} // namespace haylen::graphics2d
