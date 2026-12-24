#include "haylen/3d/graphics/Billboard3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <stdexcept>

#include "haylen/math/Color.hpp"

namespace haylen::graphics3d {

void Billboard3D::check() const {
    if (!(std::isfinite(pixelsPerMeter) && pixelsPerMeter > 0.0F)) {
        throw std::invalid_argument("The pixels per meter of a sprite or a text of 3D must be a finite number above 0.");
    }

    if (renderOrder < Material3D::kMinRenderOrder || renderOrder > Material3D::kMaxRenderOrder) {
        throw std::invalid_argument(std::format("The render order of a sprite or a text of 3D must be from {} to {}.", Material3D::kMinRenderOrder, Material3D::kMaxRenderOrder));
    }
}

Material3D::Options Billboard3D::makeMaterial(const graphics::Shader& shader) const {
    Material3D::Options options;
    options.model = lit ? Material3D::Model::Lit : Material3D::Model::Unlit;
    options.alphaMode = Material3D::AlphaMode::Blend;
    options.renderOrder = renderOrder;
    options.doubleSided = true;
    options.singlePass = true;
    options.clipCap = Material3D::ClipCap{};
    options.overlay = !depthTest;
    options.toneMapped = toneMapped;
    options.fog = fog;
    options.shader = shader;
    return options;
}

void Billboard3D::setFacing(Material3D& material, std::string_view uniform) const {
    material.set(uniform, math::Color{static_cast<float>(mode), screenSize ? 1.0F : 0.0F, 0.0F, 0.0F});
}

// A flat mesh that turns may lie along any direction around its origin, so its box reaches as far along every axis.
math::Box3D Billboard3D::getTurningBounds(const math::Box3D& box) noexcept {
    const float radius = std::hypot(std::max(std::abs(box.min.x), std::abs(box.max.x)), std::max(std::abs(box.min.y), std::abs(box.max.y)));
    return {.min = {-radius, -radius, -radius}, .max = {radius, radius, radius}};
}

} // namespace haylen::graphics3d
