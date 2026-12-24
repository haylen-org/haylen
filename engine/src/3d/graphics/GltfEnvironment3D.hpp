#pragma once

#include <array>
#include <cstddef>
#include <optional>
#include <vector>

#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/3d/graphics/ModelData3D.hpp"
#include "haylen/graphics/ImageDecoders.hpp"

namespace haylen::graphics3d {

// Reads the image-based light of `EXT_lights_image_based` that the scene of a glTF document shows into the environment of a model: the faces of the sharp level of its reflection as textures of linear light, which the renderer filters by roughness itself, the radiance of its harmonics, its intensity and its rotation.
class GltfEnvironment3D final {
  public:
    // Appends the six faces to the textures and returns the environment, or nothing for a scene without an image-based light. Throws `gltf::GltfReadError3D` for a face that is not a square of the size the light names, and `std::runtime_error` for a face that does not decode.
    [[nodiscard]] static std::optional<ModelData3D::Environment> read(const gltf::GltfDocument3D& document, const graphics::ImageDecoders& decoders, std::vector<ModelData3D::Texture>& textures);

    // The image-based light of the scene that the document shows, or nothing for a scene without one.
    [[nodiscard]] static std::optional<std::size_t> findLight(const gltf::GltfDocument3D& document);

    // The linear light of an image that is a face of an image-based light with a side of so many pixels, four floats for each pixel. Throws as `read` does.
    [[nodiscard]] static std::vector<float> readFaceLight(const gltf::GltfDocument3D& document, const graphics::ImageDecoders& decoders, std::size_t image, int side);

    // Appends the light of the six faces of a cube, images with a side of so many pixels, to the textures and returns their places there. Throws as `read` does.
    [[nodiscard]] static std::array<std::size_t, 6> readFaces(const gltf::GltfDocument3D& document, const graphics::ImageDecoders& decoders, const std::array<std::size_t, 6>& images, int side, std::vector<ModelData3D::Texture>& textures);

  private:
    // Harmonics of irradiance hold the light of each band through the cosine lobe of that band, which the radiance of a light divides out.
    static constexpr std::array<float, 9> kCosineLobes{3.14159265F, 2.09439510F, 2.09439510F, 2.09439510F, 0.78539816F, 0.78539816F, 0.78539816F, 0.78539816F, 0.78539816F};

    [[nodiscard]] static ModelData3D::Texture readFace(const gltf::GltfDocument3D& document, const graphics::ImageDecoders& decoders, std::size_t image, int side);
};

} // namespace haylen::graphics3d
