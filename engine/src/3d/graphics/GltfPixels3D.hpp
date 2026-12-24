#pragma once

#include <cstddef>

#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/ImageDecoders.hpp"

namespace haylen::graphics3d {

// Decodes the images of a glTF document that the engine works on as pixels: the maps of the layers of the materials, the pictures of textures before their videos play and the images that procedural graphs read.
class GltfPixels3D final {
  public:
    // A KTX2 image of Basis Universal transcodes to its pixels whatever the device samples. Throws as `gltf::GltfDocument3D::decodeImage` does, and `gltf::GltfReadError3D` for a KTX2 image that is no flat image of low dynamic range.
    [[nodiscard]] static graphics::Image decode(const gltf::GltfDocument3D& document, std::size_t image, const graphics::ImageDecoders& decoders);
};

} // namespace haylen::graphics3d
