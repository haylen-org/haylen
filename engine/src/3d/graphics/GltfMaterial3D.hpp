#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <tuple>
#include <vector>

#include "haylen/3d/gltf/Document.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/ModelData3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/ImageDecoders.hpp"
#include "haylen/graphics/Texture.hpp"

namespace haylen::graphics3d {

// Reads the materials of a glTF document into the materials of a model, with the textures they read decoded once for each image, sampler and color space, and the images of the maps of each material packed into the layers of its map texture.
class GltfMaterial3D final {
  public:
    struct Result {
        std::vector<ModelData3D::Texture> textures;
        std::vector<ModelData3D::Material> materials;
    };

    // Throws as `ModelData3D::fromGltf` does.
    [[nodiscard]] static Result read(const gltf::Document& document, const gpu::Device::Capabilities& device, const graphics::ImageDecoders& decoders);

    // Reads the materials without a texture or a map, for the shapes of the model alone, so no image decodes.
    [[nodiscard]] static Result readWithoutImages(const gltf::Document& document);

  private:
    using TextureKey = std::tuple<std::size_t, std::optional<std::size_t>, graphics::Texture::ColorSpace>;

    // What decodes the images of the document.
    struct Decoding {
        const gpu::Device::Capabilities& device;
        const graphics::ImageDecoders& decoders;
    };

    GltfMaterial3D(const gltf::Document& source, const Decoding* images) noexcept : document(source), decoding(images) {}

    [[nodiscard]] Result readMaterials();
    [[nodiscard]] ModelData3D::Material readMaterial(std::size_t material);
    void readSurface(const gltf::Material& source, ModelData3D::Material& result, const std::string& owner);
    void readLayers(const gltf::Material& source, ModelData3D::Material& result, const std::string& owner);
    [[nodiscard]] Material3D::Map readMap(const std::optional<gltf::Material::TextureInfo>& info, std::vector<std::size_t>& images, const std::string& owner);

    // The place of the texture among those of the result, or nothing without the decoding of images.
    [[nodiscard]] std::optional<std::size_t> readTexture(const gltf::Material::TextureInfo& info, graphics::Texture::ColorSpace colorSpace, const std::string& owner);
    [[nodiscard]] std::size_t findImage(std::size_t texture, const std::string& owner) const;
    [[nodiscard]] graphics::Image decodePixels(std::size_t image) const;
    [[nodiscard]] Material3D::TextureTransform readTransform(const gltf::Material::TextureInfo& info, const std::string& owner);

    // The set of the meshes, the first or the second, that holds a set of texture coordinates of the file for the material being read, which keeps its place while no other set of the material took it.
    [[nodiscard]] int placeCoordinates(std::uint32_t set, const std::string& owner);
    [[nodiscard]] graphics::Texture::Options readSampling(std::optional<std::size_t> sampler) const;
    [[nodiscard]] static graphics::Texture::Wrap readWrap(gltf::Sampler::Wrap wrap) noexcept;
    [[nodiscard]] static math::Color readColor(math::Vec3 linear) noexcept;

    const gltf::Document& document;
    const Decoding* decoding = nullptr;
    Result result;
    std::map<TextureKey, std::size_t> textures;

    // The set of the file that each set of the meshes holds for the material being read, none until a texture reads it.
    std::array<std::optional<std::uint32_t>, 2> coordinates{};
};

} // namespace haylen::graphics3d
