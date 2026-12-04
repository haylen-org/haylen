#include "haylen/3d/graphics/Material3D.hpp"

#include <atomic>
#include <cmath>
#include <format>
#include <stdexcept>

namespace haylen::graphics3d {

// The options of a material, the version of its last change and its number.
struct Material3D::State {
    Options options;
    std::uint32_t id = 0;
    std::uint32_t version = 1;

    // The numbers taken so far, from any thread that makes materials.
    static std::atomic<std::uint32_t> lastId;
};

std::atomic<std::uint32_t> Material3D::State::lastId{0};

Material3D Material3D::create(const Options& options) {
    check(options);
    auto made = std::make_shared<State>();
    made->options = options;
    made->id = ++State::lastId;
    return Material3D(std::move(made));
}

Material3D Material3D::create() {
    return create(Options{});
}

bool Material3D::hasSurfaceTextures() const noexcept {
    const Options& options = state->options;
    return options.metallicRoughnessTexture.isValid() || options.normalTexture.isValid() || options.occlusionTexture.isValid() || options.emissiveTexture.isValid();
}

const Material3D::Options& Material3D::getOptions() const noexcept {
    return state->options;
}

void Material3D::setOptions(const Options& value) {
    check(value);
    state->options = value;
    ++state->version;
}

std::uint32_t Material3D::getId() const noexcept {
    return state->id;
}

std::uint32_t Material3D::getVersion() const noexcept {
    return state->version;
}

void Material3D::check(const Options& options) {
    if (!isFinite(options.baseColor)) {
        throw std::invalid_argument("The base color of a material must hold finite numbers.");
    }

    if (!isFinite(options.emissiveColor)) {
        throw std::invalid_argument("The emissive color of a material must hold finite numbers.");
    }

    if (!(options.alphaCutoff >= 0.0F && options.alphaCutoff <= 1.0F)) {
        throw std::invalid_argument("The alpha cutoff of a material must lie from 0 to 1.");
    }

    if (!(options.metallic >= 0.0F && options.metallic <= 1.0F)) {
        throw std::invalid_argument("The metallic share of a material must lie from 0 to 1.");
    }

    if (!(options.roughness >= 0.0F && options.roughness <= 1.0F)) {
        throw std::invalid_argument("The roughness of a material must lie from 0 to 1.");
    }

    if (!(options.occlusionStrength >= 0.0F && options.occlusionStrength <= 1.0F)) {
        throw std::invalid_argument("The occlusion strength of a material must lie from 0 to 1.");
    }

    if (!std::isfinite(options.normalScale)) {
        throw std::invalid_argument("The normal scale of a material must be a finite number.");
    }

    if (!(std::isfinite(options.emissiveStrength) && options.emissiveStrength >= 0.0F)) {
        throw std::invalid_argument("The emissive strength of a material must be a finite number of 0 or more.");
    }

    if (!(options.transmission >= 0.0F && options.transmission <= 1.0F)) {
        throw std::invalid_argument("The transmission of a material must lie from 0 to 1.");
    }

    if (!(std::isfinite(options.ior) && options.ior >= 1.0F)) {
        throw std::invalid_argument("The index of refraction of a material must be a finite number of 1 or more.");
    }

    if (!(std::isfinite(options.thickness) && options.thickness >= 0.0F)) {
        throw std::invalid_argument("The thickness of a material must be a finite number of 0 or more.");
    }

    if (!isFinite(options.attenuationColor)) {
        throw std::invalid_argument("The attenuation color of a material must hold finite numbers.");
    }

    if (!(options.attenuationDistance > 0.0F)) {
        throw std::invalid_argument("The attenuation distance of a material must be above 0, or infinite for light that keeps its color.");
    }

    if (options.transmission > 0.0F && options.model == Model::Unlit) {
        throw std::invalid_argument("An unlit material lets no light through, so its transmission must be 0. Make it lit, or set its transmission to 0.");
    }

    if (options.transmission > 0.0F && (options.alphaMode == AlphaMode::Mask || options.alphaMode == AlphaMode::Hashed)) {
        throw std::invalid_argument("A material with transmission takes the alpha mode \"opaque\" or \"blend\", since light passes through all of it.");
    }

    checkTexture(options.baseColorTexture, "base color");
    checkTexture(options.metallicRoughnessTexture, "metallic and roughness");
    checkTexture(options.normalTexture, "normal");
    checkTexture(options.occlusionTexture, "occlusion");
    checkTexture(options.emissiveTexture, "emissive");
    checkData(options.metallicRoughnessTexture, "metallic and roughness");
    checkData(options.normalTexture, "normal");
    checkData(options.occlusionTexture, "occlusion");
}

// The metallic share, the roughness, the normal and the occlusion are values that a surface reads as they are, so a texture of colors would bend them by the curve of sRGB.
void Material3D::checkData(const graphics::Texture& texture, std::string_view role) {
    if (texture.isValid() && texture.getColorSpace() != graphics::Texture::ColorSpace::Linear) {
        throw std::invalid_argument(std::format("The {} texture of a material holds values, not colors, so it takes a texture of the color space \"linear\", such as one loaded with the option colorSpace = \"linear\", not one of \"{}\".", role, graphics::Texture::colorSpaceName(texture.getColorSpace())));
    }
}

void Material3D::checkTexture(const graphics::Texture& texture, std::string_view role) {
    if (texture.isValid() && texture.getType() != gpu::Device::TextureType::Flat) {
        throw std::invalid_argument(std::format("The {} texture of a material must be a flat texture, not one of the kind \"{}\".", role, graphics::Texture::typeName(texture.getType())));
    }
}

bool Material3D::isFinite(math::Color color) noexcept {
    return std::isfinite(color.r) && std::isfinite(color.g) && std::isfinite(color.b) && std::isfinite(color.a);
}

} // namespace haylen::graphics3d
