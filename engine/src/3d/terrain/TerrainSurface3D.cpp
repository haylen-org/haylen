#include "haylen/3d/terrain/TerrainSurface3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <optional>
#include <stdexcept>
#include <utility>

#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/math/AngleLimit.hpp"

namespace haylen::terrain3d {

TerrainSurface3D::TerrainSurface3D(Options value) {
    setOptions(std::move(value));
}

void TerrainSurface3D::setOptions(Options value) {
    if (value.layers.empty() || value.layers.size() > kMaxLayers) {
        throw std::invalid_argument(std::format("A terrain surface describes from 1 to {} paint layers.", kMaxLayers));
    }

    for (const Layer& layer : value.layers) {
        const bool finite = std::isfinite(layer.tile) && std::isfinite(layer.roughness) && std::isfinite(layer.metallic) && std::isfinite(layer.normalStrength);
        const bool shares = layer.roughness >= 0.0F && layer.roughness <= 1.0F && layer.metallic >= 0.0F && layer.metallic <= 1.0F && layer.normalStrength >= 0.0F && layer.normalStrength <= 1.0F;
        if (!finite || layer.tile <= 0.0F || !shares) {
            throw std::invalid_argument("A layer of a terrain surface needs a tile above 0 meters and a roughness, a metallic share and a normal strength from 0 to 1.");
        }
    }

    const std::array<float, 7> numbers{value.blendDepth, value.slopeStart, value.slopeFinish, value.farStart, value.farFinish, value.farScale, value.stochasticCell};
    if (!std::ranges::all_of(numbers, [](float number) { return std::isfinite(number); })) {
        throw std::invalid_argument("The numbers of a terrain surface must be finite.");
    }

    if (value.slopeStart < 0.0F || !math::AngleLimit::quarterTurn().holds(value.slopeFinish) || value.slopeFinish <= value.slopeStart) {
        throw std::invalid_argument("The slopes of a terrain surface lie from 0 to a right angle in radians, with the finish above the start.");
    }

    if (value.blendDepth < 0.0F || value.farStart < 0.0F || value.farFinish < value.farStart || value.farScale < 1.0F || value.stochasticCell < 0.0F) {
        throw std::invalid_argument("A terrain surface needs a blend depth of 0 or more, far distances of 0 or more with the finish at or above the start, a far scale of 1 or more and a stochastic cell of 0 or more.");
    }

    options = std::move(value);
}

void TerrainSurface3D::writeWeights(const Terrain3D& terrain, int firstLayer, std::span<std::uint8_t> pixels) {
    const int side = terrain.getOptions().resolution;
    writeWeights(terrain, firstLayer, pixels, {0, 0, side, side});
}

void TerrainSurface3D::writeWeights(const Terrain3D& terrain, int firstLayer, std::span<std::uint8_t> pixels, gpu::Device::Region region) {
    const auto side = static_cast<std::size_t>(terrain.getOptions().resolution);
    const std::size_t samples = side * side;
    if (pixels.size() != samples * 4) {
        throw std::invalid_argument(std::format("The weights of a terrain of {} samples take {} bytes of RGBA pixels.", samples, samples * 4));
    }

    const auto layers = static_cast<std::size_t>(terrain.getOptions().layers);
    const std::span<const std::uint8_t> weights = terrain.getWeights();
    for (int row = region.y; row < region.y + region.height; ++row) {
        const std::size_t first = static_cast<std::size_t>(row) * side + static_cast<std::size_t>(region.x);
        for (std::size_t sample = first; sample < first + static_cast<std::size_t>(region.width); ++sample) {
            for (std::size_t channel = 0; channel < kPaintLayers; ++channel) {
                const std::size_t layer = static_cast<std::size_t>(firstLayer) + channel;
                pixels[sample * 4 + channel] = layer < layers ? weights[sample * layers + layer] : 0;
            }
        }
    }
}

void TerrainSurface3D::update(graphics::Device& device, const std::shared_ptr<const Terrain3D>& terrain, graphics3d::Material3D& material) {
    checkMaterial(material);
    if (static_cast<std::size_t>(terrain->getOptions().layers) > options.layers.size()) {
        throw std::invalid_argument(std::format("The terrain has {} paint layers, while its surface describes {}. Give the surface a layer for each paint layer of the terrain.", terrain->getOptions().layers, options.layers.size()));
    }

    const int side = terrain->getOptions().resolution;
    const int layers = (terrain->getOptions().layers + kPaintLayers - 1) / kPaintLayers;
    const bool fresh = side != weights->resolution || layers != weights->layers;
    if (fresh) {
        const bool first = !weights->texture.isValid();
        weights->make(device, side, layers);
        if (first) {
            device.follow(weights);
        }
    }

    // The array takes the weights that changed, and all of them only once another terrain takes the surface.
    const std::weak_ptr<const Terrain3D>& written = weights->written;
    const bool same = !written.owner_before(terrain) && !terrain.owner_before(written) && !written.expired();
    if (fresh || !same) {
        weights->take(device, terrain, {0, 0, side, side});
    } else if (const std::optional<Terrain3D::Block> painted = terrain->findPainted(weights->revision)) {
        weights->take(device, terrain, {painted->column, painted->row, painted->columns, painted->rows});
    }

    material.setTexture("terrain_weights", weights->texture);
    writeUniforms(*terrain, material);
}

void TerrainSurface3D::Weights::make(graphics::Device& device, int side, int count) {
    graphics::Texture::Options imageOptions;
    imageOptions.filter = graphics::Texture::Filter::Linear;
    imageOptions.mipmaps = false;
    imageOptions.colorSpace = graphics::Texture::ColorSpace::Linear;
    imageOptions.announcesLoss = false;
    const graphics::Device::TextureData shape{.type = gpu::Device::TextureType::Array, .width = side, .height = side, .layers = count};
    texture = device.createDynamicTexture(shape, math::Color{0.0F, 0.0F, 0.0F, 0.0F}, imageOptions);
    pixels.resize(static_cast<std::size_t>(side) * static_cast<std::size_t>(side) * 4);
    resolution = side;
    layers = count;
}

void TerrainSurface3D::Weights::take(graphics::Device& device, const std::shared_ptr<const Terrain3D>& terrain, gpu::Device::Region region) {
    // Every layer takes the same regions, and an upload that still waits joins this one.
    if (const std::optional<gpu::Device::Region> waiting = texture.getResource()->getWaitingRegion(0)) {
        region = region.merged(*waiting);
    }

    for (int layer = 0; layer < layers; ++layer) {
        writeWeights(*terrain, layer * kPaintLayers, pixels, region);
        device.updateTexture(texture, layer, pixels, region);
    }

    written = terrain;
    revision = terrain->getRevision();
}

void TerrainSurface3D::Weights::write(graphics::Device& device) {
    if (const std::shared_ptr<const Terrain3D> terrain = written.lock()) {
        take(device, terrain, {0, 0, resolution, resolution});
    }
}

// The array covers the terrain from half a sample before its first sample to half a sample past its last, so the center of each pixel lies on its sample.
void TerrainSurface3D::writeUniforms(const Terrain3D& terrain, graphics3d::Material3D& material) const {
    const Terrain3D::Options& shape = terrain.getOptions();
    const float spacing = terrain.getSpacing();
    const float across = 1.0F / (static_cast<float>(shape.resolution) * spacing);
    material.set("terrain_area", std::array<float, 4>{shape.position.x - spacing * 0.5F, shape.position.z - spacing * 0.5F, across, across});
    material.set("terrain_place", std::array<float, 4>{shape.position.x, shape.position.y, shape.position.z, 0.0F});
    material.set("terrain_settings", std::array<float, 4>{static_cast<float>(shape.layers), options.blendDepth, std::cos(options.slopeStart), std::cos(options.slopeFinish)});
    material.set("terrain_distance", std::array<float, 4>{options.farStart, options.farFinish, options.farScale, options.stochasticCell});
    material.set("terrain_textures", std::array<float, 4>{material.getTexture("terrain_colors").isSampledEncoded() ? 1.0F : 0.0F, 0.0F, 0.0F, 0.0F});

    // Without a texture of normals the ground keeps its shape, and the shader reads none.
    const bool hasNormals = material.getTexture("terrain_normals").isValid();
    std::array<float, kMaxLayers * 4> layers{};
    for (std::size_t index = 0; index < options.layers.size(); ++index) {
        const Layer& layer = options.layers[index];
        layers[index * 4] = layer.tile;
        layers[index * 4 + 1] = layer.roughness;
        layers[index * 4 + 2] = layer.metallic;
        layers[index * 4 + 3] = hasNormals ? layer.normalStrength : 0.0F;
    }

    material.set("terrain_layers", layers);
}

bool TerrainSurface3D::suits(const graphics3d::Material3D& material) noexcept {
    const graphics::Shader& shader = material.getOptions().shader;
    return shader.isValid() && shader.findUniform("terrain_layers") != nullptr && shader.findTexture("terrain_weights") != nullptr;
}

void TerrainSurface3D::checkMaterial(const graphics3d::Material3D& material) {
    if (!suits(material)) {
        throw std::invalid_argument("Only a material with the terrain surface shader of \"graphics3d.surfaceShader\" takes a terrain surface.");
    }
}

} // namespace haylen::terrain3d
