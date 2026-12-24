#pragma once

#include <optional>
#include <string_view>

#include "3d/gltf/ObjectWriter3D.hpp"
#include "haylen/3d/gltf/GltfMaterial3D.hpp"
#include "haylen/core/Json.hpp"

namespace haylen::gltf {

// Writes a material as the JSON of glTF, with each layer that it uses in the extension of the layer.
class MaterialWriter3D final {
  public:
    [[nodiscard]] static core::Json write(const GltfMaterial3D& material, ObjectWriter3D& objects);

  private:
    explicit MaterialWriter3D(const GltfMaterial3D& source, ObjectWriter3D& objectWriter);

    [[nodiscard]] core::Json writeCore();
    void writeSurfaceLayers();
    void writeValues();
    void writeTransmissionLayers();
    void writeLightMap();
    void writeImpostor();
    void setTexture(core::Json& object, std::string_view key, const std::optional<GltfMaterial3D::TextureInfo>& texture);

    // Sets a texture with the one number that its slot adds, such as the scale of a normal texture.
    void setTexture(core::Json& object, std::string_view key, const std::optional<GltfMaterial3D::TextureInfo>& texture, std::string_view factorKey, float factor);

    const GltfMaterial3D& material;
    ObjectWriter3D& objects;
    core::Json extensions;
};

} // namespace haylen::gltf
