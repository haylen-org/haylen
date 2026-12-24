#pragma once

#include "haylen/3d/gltf/GltfAnimationPointer3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

// The values of the properties of a material that the pointers of a glTF file name, in the numbers of the file, for the clips that animate them and the behavior graphs that read and change them. The colors of glTF are linear and become the colors of a material, and a texture transform reaches the transform of the texture or of the map that reads that texture.
class MaterialPointer3D final {
  public:
    [[nodiscard]] static math::Vec4 read(const Material3D::Options& options, const gltf::GltfAnimationPointer3D& pointer);
    static void write(Material3D::Options& options, const gltf::GltfAnimationPointer3D& pointer, math::Vec4 value);

  private:
    template <typename Options> [[nodiscard]] static auto& findTransform(Options& options, gltf::GltfAnimationPointer3D::Texture texture);
};

} // namespace haylen::graphics3d
