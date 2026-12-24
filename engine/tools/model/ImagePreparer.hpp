#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/graphics/Image.hpp"
#include "model/GltfRepacker.hpp"
#include "model/TextureEncoder.hpp"

namespace haylen::tools::model {

// Encodes the images inside a glTF file, in its buffers or in `data:` URIs, into KTX2 textures that its materials take through `KHR_texture_basisu`, as the texture profile of a `models` profile of `haylen.json` asks. What the materials read tells how each image encodes: base colors and emissions as colors of sRGB, normal maps as directions and every other map as plain values, each with its mip levels. An image in a file beside the model belongs to the app, whose texture profiles name it by its path, so it stays as it is, and so do the images of the layers of a material, of a lightmap, of a reflection probe, of an image-based light, of a procedural graph and of a texture with a video, whose pixels the engine reads itself.
class ImagePreparer final {
  public:
    // How the images encode. The type `ModelImagePreparation` of the type registry describes the quality and the size, and the formats, which are tried for each image in order, come beside them.
    struct Options {
        std::vector<TextureEncoder::Format> formats;
        double textureQuality = 0.5;
        std::uint32_t textureMaxSize = graphics::Image::kMaxSide;

        static void describe(core::TypeBuilder<Options>& type);
    };

    // What became of one image inside the file: the name of its encoding with its size in pixels, or the reason it stayed as it was.
    struct Image {
        std::size_t image = 0;
        int width = 0;
        int height = 0;
        std::string encoding;
        std::string kept;
    };

    // Writes the encoded images into the file of the repacker and returns what became of each image inside the file that a material or a light reads. Throws the errors of `TextureEncoder::encode` for an image that is damaged or that no format holds.
    [[nodiscard]] static std::vector<Image> prepare(GltfRepacker& repacker, const gltf::GltfDocument3D& document, const Options& options);

  private:
    // What the materials and the lights of a file read an image as.
    struct Uses {
        bool colors = false;
        bool directions = false;
        bool values = false;
        bool pixels = false;
    };

    ImagePreparer(GltfRepacker& target, const gltf::GltfDocument3D& source) : repacker(target), document(source) {}

    void findUses();
    void addUse(const std::optional<gltf::GltfMaterial3D::TextureInfo>& map, bool Uses::* use);
    void nameTextures(const std::set<std::size_t>& encoded);
    // Every image that the textures name, those of their fallbacks too.
    [[nodiscard]] std::set<std::size_t> findNamed() const;
    // The image that a texture shows, which its KTX2 and WebP extensions name before its source, as the renderer takes it.
    [[nodiscard]] static std::optional<std::size_t> findImage(const core::Json& texture);

    GltfRepacker& repacker;
    const gltf::GltfDocument3D& document;
    std::map<std::size_t, Uses> uses;
};

} // namespace haylen::tools::model
