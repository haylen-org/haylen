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
    const math::Color& color = options.baseColor;
    if (!(std::isfinite(color.r) && std::isfinite(color.g) && std::isfinite(color.b) && std::isfinite(color.a))) {
        throw std::invalid_argument("The base color of a material must hold finite numbers.");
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

    if (options.baseColorTexture.isValid() && options.baseColorTexture.getType() != gpu::Device::TextureType::Flat) {
        throw std::invalid_argument(std::format("The base color texture of a material must be a flat texture, not one of the kind \"{}\".", graphics::Texture::typeName(options.baseColorTexture.getType())));
    }
}

} // namespace haylen::graphics3d
