#pragma once

#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/ModelData3D.hpp"
#include "haylen/graphics/Texture.hpp"

namespace haylen::graphics3d {

class Shaders3D;

// Makes the material that shows a model through the views of its impostor, which the surface shader `octahedral3d` reads, for the impostor of a model file and for one that the renderer bakes.
class ImpostorMaterial3D final {
  public:
    // The look gives the colors, the emissive colors and the occlusion, roughness and metallic share of the views in its base color, emissive and metallic roughness textures, which its factors multiply, and the last texture their normals and depths.
    [[nodiscard]] static Material3D create(const Shaders3D& shaders, const Material3D::Options& look, const ModelData3D::Impostor& impostor, const graphics::Texture& normalDepth);
};

} // namespace haylen::graphics3d
