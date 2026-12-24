#include "haylen/3d/graphics/DrawOptions3D.hpp"

#include <format>
#include <stdexcept>

namespace haylen::graphics3d {

void DrawOptions3D::check() const {
    if (renderOrder < Material3D::kMinRenderOrder || renderOrder > Material3D::kMaxRenderOrder) {
        throw std::invalid_argument(std::format("The render order of lines or points of 3D must be from {} to {}.", Material3D::kMinRenderOrder, Material3D::kMaxRenderOrder));
    }
}

Material3D::Options DrawOptions3D::makeMaterial(const graphics::Shader& shader, bool translucent) const {
    Material3D::Options options;
    options.model = lit ? Material3D::Model::Lit : Material3D::Model::Unlit;
    options.alphaMode = Material3D::AlphaMode::Blend;
    options.depthWrite = translucent || !depthTest ? Material3D::DepthWrite::Never : Material3D::DepthWrite::Always;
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

} // namespace haylen::graphics3d
