#pragma once

#include <cstddef>
#include <optional>
#include <vector>

#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/3d/gltf/GltfMesh3D.hpp"
#include "haylen/3d/graphics/SplatData3D.hpp"

namespace haylen::graphics3d {

// Reads the primitives of `KHR_gaussian_splatting` of a mesh of a glTF document into one cloud of splats: the splats of every such primitive one after another, each point of a primitive one splat, in the order of its indices where it has them, with the harmonics of the highest degree among the primitives, so a primitive of a lower degree takes zeros for the coefficients it lacks. The splats of a primitive with `KHR_gaussian_splatting_compression_spz_2` come from its compressed file.
class GltfSplats3D final {
  public:
    // Returns nothing for a mesh without such primitives. Throws `gltf::GltfReadError3D` for primitives of one mesh in different color spaces, a compressed file that does not decode or holds another number of splats than the attributes of its primitive, an index past the vertices of its primitive, for splats that `SplatData3D::validate` refuses, and as `gltf::AccessorReader3D::readFloats` does.
    [[nodiscard]] static std::optional<SplatData3D> read(const gltf::GltfDocument3D& document, std::size_t mesh);

  private:
    [[nodiscard]] static SplatData3D readVertices(const gltf::GltfDocument3D& document, const gltf::GltfMesh3D::Primitive& primitive);
    [[nodiscard]] static SplatData3D decodeVertices(const gltf::GltfDocument3D& document, std::size_t mesh, const gltf::GltfMesh3D::Primitive& primitive);
    static void append(const gltf::GltfDocument3D& document, const gltf::GltfMesh3D::Primitive& primitive, const SplatData3D& vertices, SplatData3D& cloud);
    [[nodiscard]] static SplatData3D::ColorSpace toColorSpace(gltf::GltfMesh3D::Primitive::GaussianSplatting::ColorSpace value) noexcept;
};

} // namespace haylen::graphics3d
