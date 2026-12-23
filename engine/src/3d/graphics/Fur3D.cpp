#include "haylen/3d/graphics/Fur3D.hpp"

#include <array>
#include <cmath>
#include <stdexcept>

namespace haylen::graphics3d {

void Fur3D::writeTo(Material3D& material) const {
    const Material3D::Options& options = material.getOptions();
    if (!options.shader.isValid() || options.shader.findUniform("fur_shape") == nullptr || options.shader.findUniform("fur_strands") == nullptr) {
        throw std::invalid_argument("Only a material with the fur surface shader of \"graphics3d.surfaceShader\" takes a coat of fur.");
    }

    if (options.alphaMode != Material3D::AlphaMode::Mask && options.alphaMode != Material3D::AlphaMode::Hashed) {
        throw std::invalid_argument("The shells of fur show its strands by what their alpha cuts away, so a material of fur takes the alpha mode \"mask\" or \"hashed\".");
    }

    check();
    const math::Color coat = color.getLinear();
    const float encoded = texture.isSampledEncoded() ? 1.0F : 0.0F;
    material.set("fur_shape", std::array<float, 4>{length, droop, windInfluence, 0.0F});
    material.set("fur_color", std::array<float, 4>{coat.r, coat.g, coat.b, coat.a});
    material.set("fur_strands", std::array<float, 4>{density.x, density.y, thickness, lengthVariation});
    material.set("fur_look", std::array<float, 4>{rootShade, roughness, shadeVariation, encoded});
    material.setTexture("fur_texture", texture);
}

void Fur3D::check() const {
    const bool finite = std::isfinite(length) && std::isfinite(droop) && std::isfinite(windInfluence) && std::isfinite(density.x) && std::isfinite(density.y) && std::isfinite(color.r) && std::isfinite(color.g) && std::isfinite(color.b) && std::isfinite(color.a);
    if (!finite || length < 0.0F || droop < 0.0F || windInfluence < 0.0F || density.x < 1.0F || density.y < 1.0F) {
        throw std::invalid_argument("A coat of fur needs finite numbers, a length, a droop and a wind influence of 0 or more and a density of 1 strand or more along each texture coordinate.");
    }

    if (!isShare(lengthVariation) || !isShare(thickness) || !isShare(rootShade) || !isShare(roughness) || !isShare(shadeVariation)) {
        throw std::invalid_argument("The length variation, the thickness, the root shade, the roughness and the shade variation of a coat of fur must lie from 0 to 1.");
    }
}

bool Fur3D::isShare(float value) noexcept {
    return value >= 0.0F && value <= 1.0F;
}

} // namespace haylen::graphics3d
