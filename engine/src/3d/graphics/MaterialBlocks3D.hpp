#pragma once

#include <array>

#include "haylen/3d/graphics/Material3D.hpp"

namespace haylen::graphics3d {

// The numbers of a material as the shaders of 3D read them, which the standard surface takes in its uniform blocks and the paths of `pathmaterial3d.glsl` in the records of their materials.
class MaterialBlocks3D final {
  public:
    // The material block of the standard surface, `mesh3d_material` of `mesh3d.glsl`, laid out under the std140 rules.
    struct Surface {
        std::array<float, 4> baseColor{};
        std::array<float, 4> settings{};
        std::array<float, 4> surface{};
        std::array<float, 4> emission{};
        std::array<float, 4> transmission{};
        std::array<float, 4> attenuation{};
        std::array<float, 4> volume{};
        std::array<float, 4> projection{};
        std::array<float, 4> model{};
        std::array<float, 4> sky{};
        std::array<std::array<float, 4>, 10> textures{};
    };

    // The two rows of the turn of the texture coordinates of a texture or a map, as the standard surface reads them.
    struct Rows {
        std::array<float, 4> first{};
        std::array<float, 4> second{};
    };

    // The block of the extensions of the standard surface, `mesh3d_extensions` of `mesh3d.glsl`, laid out under the std140 rules, with two rows for each map of the material.
    struct Extensions {
        std::array<float, 4> clearcoat{};
        std::array<float, 4> sheen{};
        std::array<float, 4> specular{};
        std::array<float, 4> iridescence{};
        std::array<float, 4> anisotropy{};
        std::array<float, 4> diffuseTransmission{};
        std::array<float, 4> flakes{};
        std::array<float, 4> flakeColor{};
        std::array<float, 4> subsurface{};
        std::array<float, 4> subsurfaceRadius{};
        std::array<float, 4> relief{};
        std::array<float, 4> displacement{};
        std::array<float, 4> shading{};
        std::array<float, 4> transmissionScatter{};
        std::array<std::array<float, 4>, 58> maps{};
    };

    // Takes the way that the alpha of the material draws and the turn of the noise of hashed alpha, which `mesh3d.glsl` describes.
    [[nodiscard]] static Surface makeSurface(const Material3D::Options& options, float alphaDraw, float noise) noexcept;
    [[nodiscard]] static Extensions makeExtensions(const Material3D::Options& options) noexcept;

  private:
    // More levels than an image has, so the bound of a light map that reads all of them stays a number that every shader holds.
    static constexpr float kMostLevels = 24.0F;

    [[nodiscard]] static Rows makeRows(const Material3D::TextureTransform& transform) noexcept;
    [[nodiscard]] static int getModelNumber(Material3D::Model model) noexcept;
};

} // namespace haylen::graphics3d
