#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include "haylen/3d/gltf/Document.hpp"
#include "haylen/3d/gltf/Mesh.hpp"
#include "haylen/3d/graphics/SplatData3D.hpp"

namespace haylen::graphics3d {

// Reads the primitives of `KHR_gaussian_splatting` of a mesh of a glTF document into one cloud of splats: the splats of every such primitive one after another, each point of a primitive one splat, in the order of its indices where it has them, with the harmonics of the highest degree among the primitives, so a primitive of a lower degree takes zeros for the coefficients it lacks.
class GltfSplats3D final {
  public:
    // Returns nothing for a mesh without such primitives. Throws `gltf::ReadError` for primitives of one mesh in different color spaces and for splats that `SplatData3D::validate` refuses, and as `gltf::AccessorReader::readFloats` does.
    [[nodiscard]] static std::optional<SplatData3D> read(const gltf::Document& document, std::size_t mesh);

  private:
    static void append(const gltf::Document& document, const gltf::Mesh::Primitive& primitive, int degree, SplatData3D& cloud);
    [[nodiscard]] static std::vector<float> readAttribute(const gltf::Document& document, const gltf::Mesh::Primitive& primitive, std::string_view name, std::size_t components, const std::vector<std::uint32_t>& points);
    [[nodiscard]] static SplatData3D::ColorSpace toColorSpace(gltf::Mesh::Primitive::GaussianSplatting::ColorSpace value) noexcept;
};

} // namespace haylen::graphics3d
