#pragma once

#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics3d {

// The coat of the fur surface shader of the engine, for the fur of animals, carpets, plush and moss, which a material draws in the shells that its option `shells` counts, one slice of the strands each. A strand grows in each cell of a grid over the texture coordinates of the mesh, out along its normals, hangs by gravity and leans in the wind of the scene that `Wind3D` writes into the renderer. The strands reach past the mesh by their length, so the bounds of a mesh with long fur grow by it, through `Mesh3D::setBounds`.
class Fur3D final {
  public:
    // The length of the longest strands in meters of the mesh, which the scale of its instances multiplies, and how much shorter the shortest strands are, from 0 for a coat cut to one length to 1.
    float length = 0.04F;
    float lengthVariation = 0.4F;

    // The strands along each texture coordinate from 0 to 1, and the thickness of a strand at its root as a share of the room between two, from 0 to 1, which thins to nothing at its tip.
    math::Vec2 density{200.0F, 200.0F};
    float thickness = 0.7F;

    // How far gravity pulls the strands down, from 0 for bristles that stand out of the skin, where 1 pulls their tips as hard as the skin holds them up, and how much of the wind of the scene they take, from 0 up.
    float droop = 0.4F;
    float windInfluence = 1.0F;

    // The color of the coat, times its texture and the colors of the vertices, whose alphas give the length of the strands at each point as a share of `length`, 0 for bare skin, such as the nose and the paws of a cat.
    math::Color color = math::Color::white();
    graphics::Texture texture{};

    // How much the coat holds the light back at the roots, from 0 to 1, its roughness from 0 to 1 and how much the strands differ in their shade, from 0 to 1.
    float rootShade = 0.7F;
    float roughness = 0.45F;
    float shadeVariation = 0.25F;

    // Writes the coat into the uniforms and the texture of a material. Throws `std::invalid_argument` for a material without the fur surface shader or whose alpha mode is neither `Mask` nor `Hashed`, since the shells show the strands by what their alpha cuts away, and for a number that is not finite, a length, droop or wind influence below 0, a density below 1 or a share outside 0 to 1.
    void writeTo(Material3D& material) const;

  private:
    void check() const;
    [[nodiscard]] static bool isShare(float value) noexcept;
};

} // namespace haylen::graphics3d
