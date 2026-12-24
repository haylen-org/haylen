#include "3d/graphics/GltfPixels3D.hpp"

#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <string>
#include <vector>

#include "haylen/3d/gltf/GltfReadError3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/TextureImage.hpp"
#include "haylen/io/PackageReader.hpp"

namespace haylen::graphics3d {

graphics::Image GltfPixels3D::decode(const gltf::GltfDocument3D& document, std::size_t image, const graphics::ImageDecoders& decoders) {
    if (document.images[image].mimeType != "image/ktx2") {
        return document.decodeImage(image, graphics::Image::kMaxSide, decoders);
    }

    const std::string label = std::format("image {} of {}", image, document.file);
    const std::optional<gltf::GltfImage3D::Place>& place = document.images[image].place;
    const std::vector<std::uint8_t> left = place ? place->file->readRange(place->offset, place->length) : std::vector<std::uint8_t>();
    const graphics::TextureImage texture = graphics::TextureImage::decode(place ? left : document.getImageBytes(image), {}, gpu::Device::Capabilities{}, decoders, label);
    if (texture.getFormat() != gpu::Device::PixelFormat::Rgba8 || texture.getType() != gpu::Device::TextureType::Flat) {
        throw gltf::GltfReadError3D(gltf::GltfReadError3D::Problem::TextureSource, std::format("The KTX2 image {} of the glTF file \"{}\" is a map of a layer of a material, the picture of a texture before its video plays or an image that a procedural graph reads, which takes the pixels of one flat image of low dynamic range. Give it a PNG, JPEG or WebP image, or a KTX2 image of ETC1S or UASTC, in the tool that made the file.", image, document.file));
    }

    const std::vector<std::byte>& level = texture.getFileLevels().front();
    const auto* first = reinterpret_cast<const std::uint8_t*>(level.data());
    return {texture.getWidth(), texture.getHeight(), std::vector<std::uint8_t>(first, first + level.size())};
}

} // namespace haylen::graphics3d
