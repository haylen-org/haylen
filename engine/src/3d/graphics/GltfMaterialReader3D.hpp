#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "3d/graphics/GltfProcedurals3D.hpp"
#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/3d/graphics/MapTexture3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/ModelData3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/gpu/Language.hpp"
#include "haylen/graphics/ImageDecoders.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureImage.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::graphics3d {

// Reads the materials of a glTF document into the materials of a model, with the textures they read decoded once for each image, sampler and color space, and the images of the maps of each material packed into the layers of its map texture.
class GltfMaterialReader3D final {
  public:
    struct Result {
        std::vector<ModelData3D::Texture> textures;
        std::vector<ModelData3D::Material> materials;

        // The maps of the layers whose texture plays a video, as `ModelData3D::skippedVideos` counts them.
        std::size_t skippedVideos = 0;

        // What each procedural graph that does not paint as the load asks does instead, as `ModelData3D::proceduralNotes` holds them.
        std::vector<std::string> proceduralNotes{};
    };

    // Reads the shaders of the file with the code of one shader language, or of every language with `None`, and paints the procedural graphs of the file with `proceduralSize` texels along each side of a repeat of the texture coordinates, on the workers of the jobs unless they are null. Throws as `ModelData3D::fromGltf` does.
    [[nodiscard]] static Result read(const gltf::GltfDocument3D& document, const gpu::Device::Capabilities& device, gpu::Language language, const graphics::ImageDecoders& decoders, int proceduralSize, core::JobSystem* jobs);

    // Reads the materials without a texture or a map, for the shapes of the model alone, so no image decodes.
    [[nodiscard]] static Result readWithoutImages(const gltf::GltfDocument3D& document);

  private:
    // The color of a normal map whose normals stand straight on the surface.
    static constexpr math::Color kFlatNormal{0.5F, 0.5F, 1.0F, 1.0F};

    // The index of refraction that stands for the 0 of a file, whose surface reflects as one of an endless index, so its specular color alone sets what it reflects.
    static constexpr float kMirrorIor = 10000.0F;

    // The parts of the lightmaps of a file keep a border of two texels, of which the first smaller level still holds one.
    static constexpr float kLightMapMaxLod = 1.0F;

    using TextureKey = std::tuple<std::size_t, std::optional<std::size_t>, graphics::Texture::ColorSpace>;

    // What decodes the images of the document and paints its procedural graphs.
    struct Decoding {
        const gpu::Device::Capabilities& device;
        gpu::Language language;
        const graphics::ImageDecoders& decoders;
        GltfProcedurals3D& procedurals;
    };

    // A texture of a slot with the transform of its coordinates.
    struct Slot {
        std::optional<std::size_t> texture{};
        Material3D::TextureTransform transform{};
    };

    // What fills a layer of the map texture of a material: an image of the file or a painting.
    struct Layer {
        std::optional<std::size_t> image{};
        const GltfProcedurals3D::Painting* painting = nullptr;

        friend bool operator==(const Layer&, const Layer&) = default;
    };

    GltfMaterialReader3D(const gltf::GltfDocument3D& source, const Decoding* images) noexcept : document(source), decoding(images) {}

    [[nodiscard]] Result readMaterials();
    [[nodiscard]] ModelData3D::Material readMaterial(std::size_t material);
    [[nodiscard]] ModelData3D::Surface readShader(const gltf::GltfMaterial3D::Shader& source, const std::string& owner);
    void readSurface(const gltf::GltfMaterial3D& source, ModelData3D::Material& result, const std::string& owner);
    void readLayers(const gltf::GltfMaterial3D& source, ModelData3D::Material& result, const std::string& owner);

    // Decodes the images of the layers and packs them, once for all the materials that read the same ones.
    [[nodiscard]] std::shared_ptr<MapTexture3D::Layers> packLayers(const std::vector<Layer>& layers);

    // The map reads the layer of its image, whose colors stay in the color space of the file.
    [[nodiscard]] Material3D::Map readMap(const std::optional<gltf::GltfMaterial3D::TextureInfo>& info, graphics::Texture::ColorSpace colorSpace, std::vector<Layer>& layers, const std::string& owner);

    // Reads the image of a map with its transform and its edges, or answers `false` for a map without one.
    [[nodiscard]] bool readImageMap(const gltf::GltfMaterial3D::TextureInfo& info, Layer& source, Material3D::Map& map, const std::string& owner);

    // The texture and the transform of a slot: those of the painting of its procedural graph, or those that the file gives.
    [[nodiscard]] Slot readSlot(const gltf::GltfMaterial3D::TextureInfo& info, graphics::Texture::ColorSpace colorSpace, const std::string& owner, math::Color neutral = math::Color::white());
    [[nodiscard]] const GltfProcedurals3D::Painting* findPainting(const gltf::GltfMaterial3D::TextureInfo& info, graphics::Texture::ColorSpace colorSpace);
    [[nodiscard]] std::size_t addPainting(const GltfProcedurals3D::Painting& painting, graphics::Texture::ColorSpace colorSpace);
    [[nodiscard]] Material3D::TextureTransform placePainting(const GltfProcedurals3D::Painting& painting, const std::string& owner);

    // The place of the texture among those of the result, or nothing without the decoding of images. A texture that plays a video without an image shows the neutral color of its slot until the first frame.
    [[nodiscard]] std::optional<std::size_t> readTexture(const gltf::GltfMaterial3D::TextureInfo& info, graphics::Texture::ColorSpace colorSpace, const std::string& owner, math::Color neutral);
    [[nodiscard]] graphics::TextureImage decodeTexture(const gltf::GltfImage3D& image, std::span<const std::uint8_t> bytes, const graphics::Texture::Options& options, const std::string& label, graphics::TextureImage::Sampling sampling) const;
    [[nodiscard]] ModelData3D::Video readVideo(std::size_t texture, math::Color neutral) const;
    [[nodiscard]] std::size_t findImage(std::size_t texture, const std::string& owner) const;
    [[nodiscard]] Material3D::TextureTransform readTransform(const gltf::GltfMaterial3D::TextureInfo& info, const std::string& owner);

    // The set of the meshes, the first or the second, that holds a set of texture coordinates of the file for the material being read, which keeps its place while no other set of the material took it.
    [[nodiscard]] int placeCoordinates(std::uint32_t set, const std::string& owner);
    void placeSets(ModelData3D::Material& made) const;
    [[nodiscard]] graphics::Texture::Options readSampling(std::optional<std::size_t> sampler) const;
    [[nodiscard]] static graphics::Texture::Wrap readWrap(gltf::GltfSampler3D::Wrap wrap) noexcept;
    [[nodiscard]] static math::Color readColor(math::Vec3 linear) noexcept;

    const gltf::GltfDocument3D& document;
    const Decoding* decoding = nullptr;
    Result result;
    std::map<TextureKey, std::size_t> textures;
    std::map<const GltfProcedurals3D::Painting*, std::size_t> paintings{};

    // The layers that the materials read so far, with what they packed into.
    std::vector<std::pair<std::vector<Layer>, std::shared_ptr<MapTexture3D::Layers>>> packed{};

    // The surface shaders of the materials, by the paths of their packages.
    std::map<std::string, graphics::Shader> shaders{};

    // The textures that play a video, by their place in the file and the color space of their slot.
    std::map<std::pair<std::size_t, graphics::Texture::ColorSpace>, std::size_t> videoTextures;

    // The material being read.
    std::size_t current = 0;

    // The set of the file that each set of the meshes holds for the material being read, none until a texture reads it.
    std::array<std::optional<std::uint32_t>, 2> coordinates{};
};

} // namespace haylen::graphics3d
