#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <tuple>
#include <utility>
#include <vector>

#include "3d/graphics/ModelPlan3D.hpp"
#include "haylen/3d/gltf/Material.hpp"
#include "haylen/3d/gltf/Sampler.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/ModelExport3D.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// Makes the materials of the document of an export with the textures and the images that they read, as `GltfMaterial3D` reads them back. What glTF does not hold stays out, which the plan tells.
class ModelMaterials3D final {
  public:
    // A material of the document that shows a material of the engine under a tint of linear light.
    struct Shown {
        std::size_t material = 0;
        math::Color tint{};
    };

    ModelMaterials3D(ModelPlan3D& target, ModelExport3D::Images format) noexcept : plan(target), images(format) {}

    // The place of the material among those of the document. The tint of an instance multiplies the base color, so each tint of a material makes a material of its own.
    [[nodiscard]] std::size_t add(const Material3D& material, const math::Color& tint);

    // The materials of the document that show a material of the engine.
    [[nodiscard]] std::vector<Shown> find(const Material3D& material) const;

  private:
    using TintKey = std::array<float, 4>;
    using ImageKey = std::tuple<std::uint32_t, int, bool>;

    [[nodiscard]] gltf::Material write(const Material3D& material, const math::Color& tint);
    void writeSurface(const Material3D::Options& options, gltf::Material& result);
    void writeReflection(const Material3D::Options& options, gltf::Material& result);
    void writeTransmission(const Material3D::Options& options, gltf::Material& result);
    void writeLightMap(const Material3D::Options& options, gltf::Material& result);
    void warn(const Material3D& material);

    // A texture that a material reads as it is, whose colors carry the curve of sRGB in glTF, or none for no texture.
    [[nodiscard]] std::optional<gltf::Material::TextureInfo> addTexture(const graphics::Texture& texture, const Material3D::TextureTransform& transform, bool color);

    // A map of a layer of a material, which is one layer of its map texture. A map of baked light keeps the values of its image.
    [[nodiscard]] std::optional<gltf::Material::TextureInfo> addMap(const Material3D::Options& options, const Material3D::Map& map, bool keepsValues = false);
    [[nodiscard]] std::size_t addImage(const graphics::Texture& texture, int layer, bool encodes);
    [[nodiscard]] std::size_t addSampled(std::size_t image, const gltf::Sampler& sampler);

    [[nodiscard]] static gltf::Material::TextureInfo place(std::size_t texture, const Material3D::TextureTransform& transform);
    [[nodiscard]] static gltf::Sampler getSampler(const graphics::Texture& texture);
    [[nodiscard]] static gltf::Sampler::Wrap getWrap(graphics::Texture::Wrap wrap) noexcept;
    [[nodiscard]] static math::Vec3 getLinear(const math::Color& color) noexcept;
    [[nodiscard]] static bool isWhite(const math::Color& color) noexcept;
    [[nodiscard]] static bool isBlack(const math::Color& color) noexcept;

    ModelPlan3D& plan;
    ModelExport3D::Images images;
    std::map<std::pair<std::uint32_t, TintKey>, std::size_t> materials;
    std::map<ImageKey, std::size_t> layers;
    std::map<std::tuple<std::size_t, int, int, int, int>, std::size_t> textures;
};

} // namespace haylen::graphics3d
