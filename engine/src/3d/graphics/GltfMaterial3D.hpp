#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "haylen/3d/gltf/Document.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/ModelData3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/ImageDecoders.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::graphics3d {

// Reads the materials of a glTF document into the materials of a model, with the textures they read decoded once for each image, sampler and color space, and the images of the maps of each material packed into the layers of its map texture.
class GltfMaterial3D final {
  public:
    struct Result {
        std::vector<ModelData3D::Texture> textures;
        std::vector<ModelData3D::Material> materials;

        // The maps of the layers whose texture plays a video, as `ModelData3D::skippedVideos` counts them.
        std::size_t skippedVideos = 0;
    };

    // Throws as `ModelData3D::fromGltf` does.
    [[nodiscard]] static Result read(const gltf::Document& document, const gpu::Device::Capabilities& device, const graphics::ImageDecoders& decoders);

    // Reads the materials without a texture or a map, for the shapes of the model alone, so no image decodes.
    [[nodiscard]] static Result readWithoutImages(const gltf::Document& document);

  private:
    // The color of a normal map whose normals stand straight on the surface.
    static constexpr math::Color kFlatNormal{0.5F, 0.5F, 1.0F, 1.0F};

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

    // The place of the texture among those of the result, or nothing without the decoding of images. A texture that plays a video without an image shows the neutral color of its slot until the first frame.
    [[nodiscard]] std::optional<std::size_t> readTexture(const gltf::Material::TextureInfo& info, graphics::Texture::ColorSpace colorSpace, const std::string& owner, math::Color neutral = math::Color::white());
    [[nodiscard]] ModelData3D::Video readVideo(std::size_t texture, math::Color neutral) const;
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

    // The textures that play a video, by their place in the file and the color space of their slot.
    std::map<std::pair<std::size_t, graphics::Texture::ColorSpace>, std::size_t> videoTextures;

    // The set of the file that each set of the meshes holds for the material being read, none until a texture reads it.
    std::array<std::optional<std::uint32_t>, 2> coordinates{};
};

} // namespace haylen::graphics3d
