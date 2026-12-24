#include "3d/graphics/ImpostorMaterial3D.hpp"

#include <array>
#include <string_view>
#include <utility>

#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::graphics3d {

Material3D ImpostorMaterial3D::create(const Shaders3D& shaders, const Material3D::Options& look, const ModelData3D::Impostor& impostor, const graphics::Texture& normalDepth) {
    Material3D material = Material3D::create({.model = look.model, .alphaMode = look.alphaMode, .alphaCutoff = look.alphaCutoff, .doubleSided = look.doubleSided, .clipCap = Material3D::ClipCap{}, .shader = shaders.get("octahedral3d")});
    const auto encoded = [](const graphics::Texture& texture) { return texture.isValid() && texture.isSampledEncoded() ? 1.0F : 0.0F; };
    const float views = static_cast<float>(impostor.views);
    const float hemisphere = impostor.hemisphere ? 1.0F : 0.0F;
    const math::Color color = look.baseColor.getLinear();
    const math::Color light = look.emissiveColor.getLinear();
    material.set("octahedral_sphere", std::array<float, 4>{impostor.center.x, impostor.center.y, impostor.center.z, impostor.radius});
    material.set("octahedral_grid", std::array<float, 4>{views, hemisphere, 0.0F, 0.0F});
    material.set("octahedral_color", std::array<float, 4>{color.r, color.g, color.b, color.a});
    material.set("octahedral_emission", std::array<float, 4>{light.r * look.emissiveStrength, light.g * look.emissiveStrength, light.b * look.emissiveStrength, 0.0F});
    material.set("octahedral_surface", std::array<float, 4>{look.metallic, look.roughness, 0.0F, 0.0F});
    material.set("octahedral_views", std::array<float, 4>{views, hemisphere, encoded(look.baseColorTexture), encoded(look.emissiveTexture)});
    for (const auto& [name, texture] : std::to_array<std::pair<std::string_view, graphics::Texture>>({{"octahedral_colors", look.baseColorTexture}, {"octahedral_normals", normalDepth}, {"octahedral_surfaces", look.metallicRoughnessTexture}, {"octahedral_emissions", look.emissiveTexture}})) {
        if (texture.isValid()) {
            material.setTexture(name, texture);
        }
    }

    return material;
}

} // namespace haylen::graphics3d
