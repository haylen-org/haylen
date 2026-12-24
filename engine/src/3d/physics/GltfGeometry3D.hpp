#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

// Reads the collision geometry of a mesh of a glTF file: its positions moved by morph weights and sized by a scale, which collision shapes of glTF files take by its absolute value. Throws `std::invalid_argument` with a sentence that names the file and the mesh where triangles are asked of a mesh that draws none, and the errors of `gltf::AccessorReader3D` for data it cannot read.
class GltfGeometry3D final {
  public:
    // A mesh with the weights of its morph targets and the scale it takes, and the words that name it in messages, such as `mesh of the node 2`.
    struct Source {
        std::size_t mesh = 0;
        std::span<const float> weights{};
        math::Vec3 scale{1.0F, 1.0F, 1.0F};
        std::string subject{};
    };

    struct Surface {
        std::vector<math::Vec3> positions{};
        std::vector<std::uint32_t> indices{};
    };

    // The mesh of a node, with the weights of the node, or of its mesh when the node has none, and the scale of the node in the world. Throws `std::invalid_argument` for a node that the file lacks or that has no mesh.
    [[nodiscard]] static Source ofNode(const gltf::GltfDocument3D& document, std::size_t node);

    // The triangles of the primitives that draw triangles, strips and fans, as a list of triangles.
    [[nodiscard]] static Surface readTriangles(const gltf::GltfDocument3D& document, const Source& source);

    // Every position of every primitive.
    [[nodiscard]] static std::vector<math::Vec3> readPoints(const gltf::GltfDocument3D& document, const Source& source);

    // The matrix of the node in the world of its file, through every parent.
    [[nodiscard]] static math::Mat4 getWorldMatrix(const gltf::GltfDocument3D& document, std::size_t node);

    // The absolute scale of a matrix without shear, the lengths of its axes.
    [[nodiscard]] static math::Vec3 getScale(const math::Mat4& matrix);

  private:
    [[nodiscard]] static std::vector<math::Vec3> readPositions(const gltf::GltfDocument3D& document, const Source& source, const gltf::GltfMesh3D::Primitive& primitive);
    static void appendTriangles(const gltf::GltfMesh3D::Primitive& primitive, const std::vector<std::uint32_t>& order, std::uint32_t base, std::vector<std::uint32_t>& indices);
};

} // namespace haylen::physics3d
