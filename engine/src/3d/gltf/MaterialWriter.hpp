#pragma once

#include <optional>
#include <string_view>

#include "3d/gltf/ObjectWriter.hpp"
#include "haylen/3d/gltf/Material.hpp"
#include "haylen/core/Json.hpp"

namespace haylen::gltf {

// Writes a material as the JSON of glTF, with each layer that it uses in the extension of the layer.
class MaterialWriter final {
  public:
    [[nodiscard]] static core::Json write(const Material& material, ObjectWriter& objects);

  private:
    explicit MaterialWriter(const Material& source, ObjectWriter& objectWriter);

    [[nodiscard]] core::Json writeCore();
    void writeSurfaceLayers();
    void writeValues();
    void writeTransmissionLayers();
    void writeLightMap();
    void writeImpostor();
    void setTexture(core::Json& object, std::string_view key, const std::optional<Material::TextureInfo>& texture);

    // Sets a texture with the one number that its slot adds, such as the scale of a normal texture.
    void setTexture(core::Json& object, std::string_view key, const std::optional<Material::TextureInfo>& texture, std::string_view factorKey, float factor);

    const Material& material;
    ObjectWriter& objects;
    core::Json extensions;
};

} // namespace haylen::gltf
