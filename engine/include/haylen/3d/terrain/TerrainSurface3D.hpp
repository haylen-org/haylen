#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/terrain/Terrain3D.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Texture.hpp"

namespace haylen::terrain3d {

// Paints a terrain with the terrain surface shader of the engine: it keeps the two images of the weights of the paint layers on the GPU, four layers in each, writes them again when the terrain changes, and gives a material the images, the area they cover and how the layers look and blend. The colors and normals of the layers are texture arrays that the app gives the material as `terrain_colors` and `terrain_normals`, one layer of the arrays for each paint layer, with the height of each layer in the alpha channel of its colors. The colors may hold sRGB or linear values, which every update reads from the color space of the texture that the material holds. The layers tile by the `uv0` of the meshes of `TerrainLod3D::buildMesh`, the meters over the ground of the terrain, so they keep their place on it when the terrain moves.
class TerrainSurface3D final {
  public:
    // How a paint layer looks: the size of its tile in meters, its roughness, its metallic share and the strength of its normal texture.
    struct Layer {
        float tile = 4.0F;
        float roughness = 1.0F;
        float metallic = 0.0F;
        float normalStrength = 1.0F;
    };

    // The look of every layer in the order of the paint layers, how much the heights of the layers, from the alpha channels of their colors, raise their weights where they meet, so a higher stone shows through sand before the sand covers it, the slopes in radians where the projections along the axes of the world start and finish, the distances in meters along the camera where the far tiles start and finish with how many times larger they are, and the cell of the stochastic tiling in meters, 0 without it.
    struct Options {
        std::vector<Layer> layers{Layer{}};
        float blendDepth = 0.1F;
        float slopeStart = 0.6F;
        float slopeFinish = 0.9F;
        float farStart = 30.0F;
        float farFinish = 120.0F;
        float farScale = 4.0F;
        float stochasticCell = 0.0F;
    };

    // The most paint layers that the terrain surface shader draws.
    static constexpr std::size_t kMaxLayers = 8;

    // Throws `std::invalid_argument` as `setOptions` does.
    explicit TerrainSurface3D(Options value);

    [[nodiscard]] const Options& getOptions() const noexcept {
        return options;
    }

    // Throws `std::invalid_argument` for no layers or more than `kMaxLayers`, numbers that are not finite, a tile that is not above 0, a roughness, metallic share or normal strength outside 0 to 1, a blend depth below 0, slopes outside 0 to a right angle or a finish that is not above the start, far distances below 0 or a finish below the start, a far scale below 1 and a stochastic cell below 0.
    void setOptions(Options value);

    // Writes the weights of the terrain into the images when the terrain changed since the last update or is another terrain, makes the images on the first update, and gives the material the images and the uniforms of the surface. Allocates nothing once the images exist for a terrain of the same resolution. Throws `std::invalid_argument` for a material whose shader has no terrain surface and for a terrain with a paint layer that the options do not describe.
    void update(graphics::Device& device, const std::shared_ptr<const Terrain3D>& terrain, graphics3d::Material3D& material);

    // Whether the shader of the material is the terrain surface shader of the engine, or another one with its uniforms and images, which `update` needs.
    [[nodiscard]] static bool suits(const graphics3d::Material3D& material) noexcept;

    // The images of the weights of the layers 1 to 4 and 5 to 8, which are empty before the first update.
    [[nodiscard]] const graphics::Texture& getLowWeights() const noexcept {
        return weights->low;
    }
    [[nodiscard]] const graphics::Texture& getHighWeights() const noexcept {
        return weights->high;
    }

    // Writes the weights of four paint layers from `firstLayer` into the channels of RGBA pixels, one pixel for each sample of the terrain, row after row from the smallest z, with 0 for a layer the terrain does not have. Throws `std::invalid_argument` for pixels that are not 4 bytes for each sample.
    static void writeWeights(const Terrain3D& terrain, int firstLayer, std::span<std::uint8_t> pixels);

  private:
    static constexpr int kLayersPerImage = 4;

    // The images of the weights with the terrain and the revision they hold, which a copy of the surface shares.
    struct Weights final : graphics::Device::Content {
        void make(graphics::Device& device, int side);
        void take(graphics::Device& device, const std::shared_ptr<const Terrain3D>& terrain);

        // Writes the weights of the terrain again while it lives.
        void write(graphics::Device& device) override;

        graphics::Texture low;
        graphics::Texture high;
        std::vector<std::uint8_t> pixels;
        std::weak_ptr<const Terrain3D> written;
        std::uint32_t revision = 0;
        int resolution = 0;
    };

    void writeUniforms(const Terrain3D& terrain, graphics3d::Material3D& material) const;
    static void checkMaterial(const graphics3d::Material3D& material);

    Options options;
    std::shared_ptr<Weights> weights = std::make_shared<Weights>();
};

} // namespace haylen::terrain3d
