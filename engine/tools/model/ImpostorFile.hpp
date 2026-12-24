#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/math/Box3D.hpp"

namespace haylen::tools::model {

// Builds the glTF file of an impostor: one flat mesh that spans the box of the model, with a material of the extension `HAYLEN_impostor` that holds the images of the views, and the copyright and the metadata of the model it was baked from.
class ImpostorFile final {
  public:
    // The images of the views: their colors with the share of each pixel that the model covers in alpha, the normals with the heights in alpha, and the occlusion, the roughness and the metallic share in red, green and blue, with the light that the model gives off, where it gives some, which `emissionStrength` multiplies.
    struct Content {
        std::string name{};
        std::uint32_t views = 0;
        bool hemisphere = false;
        bool unlit = false;
        math::Box3D box{};
        float radius = 1.0F;
        float emissionStrength = 0.0F;
        graphics::Image colors{};
        graphics::Image normals{};
        graphics::Image surfaces{};
        std::optional<graphics::Image> emissions{};
    };

    // The bytes of the GLB file.
    [[nodiscard]] static std::vector<std::uint8_t> encode(const gltf::GltfDocument3D& source, const Content& content);

  private:
    explicit ImpostorFile(const gltf::GltfDocument3D& source);

    void addMesh(const Content& content);
    void addMaterial(const Content& content);
    [[nodiscard]] std::size_t addAccessor(std::span<const float> values, gltf::GltfAccessor3D::Type type);
    [[nodiscard]] gltf::GltfMaterial3D::TextureInfo addTexture(const std::string& name, const graphics::Image& image);

    // Adds the bytes to the binary chunk as a buffer view, on a boundary of four bytes.
    [[nodiscard]] std::size_t addView(std::span<const std::uint8_t> bytes);

    gltf::GltfDocument3D document;
};

} // namespace haylen::tools::model
