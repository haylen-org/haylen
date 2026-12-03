#include "3d/graphics/ViewLight3D.hpp"

#include <algorithm>
#include <cmath>

#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

bool ViewLight3D::isPlaceable(const RenderWorld3D::LightOptions& light) noexcept {
    const bool placed = light.type == RenderWorld3D::LightType::Directional || light.type == RenderWorld3D::LightType::Point || light.type == RenderWorld3D::LightType::Spot;
    return light.visible && placed;
}

std::optional<ViewLight3D::Placement> ViewLight3D::place(const RenderWorld3D::LightOptions& light, const math::Mat4& viewMatrix, const math::Mat4& projection) {
    const bool directional = light.type == RenderWorld3D::LightType::Directional;
    const math::Vec4 point = directional ? math::Vec4::fromVec3(-light.direction, 0.0F) : math::Vec4::fromVec3(light.position, 1.0F);
    const math::Vec4 seen = viewMatrix * point;
    const math::Vec4 clip = projection * seen;
    if (clip.w <= 1e-6F) {
        return std::nullopt;
    }

    return Placement{.device = {clip.x / clip.w, clip.y / clip.w}, .along = directional ? 0.0F : -seen.z, .directional = directional};
}

float ViewLight3D::findLightAtCamera(const RenderWorld3D::LightOptions& light, math::Vec3 camera) {
    if (light.type == RenderWorld3D::LightType::Directional) {
        return light.intensity;
    }

    const math::Vec3 toward = camera - light.position;
    const float distance = toward.getLength();
    const float window = light.range > 0.0F ? std::pow(std::clamp(1.0F - std::pow(distance / light.range, 4.0F), 0.0F, 1.0F), 2.0F) : 1.0F;
    float reaching = light.intensity * window / std::max(distance * distance, 1e-4F);
    if (light.type == RenderWorld3D::LightType::Spot) {
        const float cosine = math::Vec3::dot(light.direction.getNormalized(), toward / std::max(distance, 1e-6F));
        const float outer = std::cos(light.outerConeAngle);
        const float inner = std::cos(light.innerConeAngle);
        const float cone = std::clamp((cosine - outer) / std::max(inner - outer, 1e-4F), 0.0F, 1.0F);
        reaching *= cone * cone;
    }

    return reaching;
}

} // namespace haylen::graphics3d
