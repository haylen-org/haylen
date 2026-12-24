#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/core/Json.hpp"
#include "model/GltfRepacker.hpp"

namespace haylen::tools::model {

// Splits the clouds of points of a glTF file into octrees through `HAYLEN_point_octree`, so a view reads and draws only the points that it can tell apart. The points of a cloud move into the order of the nodes with every attribute they hold, their normals in bytes and their colors from 0 to 1 in 16 bits at most, and points that lie closer together than any view tells apart become one. Points that a skin or morph targets move, gaussian splats and points that hold an octree already stay as they are.
class PointPreparer final {
  public:
    // What became of one cloud.
    struct Cloud {
        std::size_t mesh = 0;
        std::size_t pointsBefore = 0;
        std::size_t points = 0;
        std::size_t nodes = 0;
    };

    PointPreparer() = delete;

    // Splits every cloud of more than `fewest` points, and returns what became of each one.
    [[nodiscard]] static std::vector<Cloud> prepare(GltfRepacker& repacker, const gltf::GltfDocument3D& document, std::uint64_t fewest);

  private:
    [[nodiscard]] static bool splits(const gltf::GltfDocument3D& document, const gltf::GltfMesh3D::Primitive& primitive, std::uint64_t fewest);
    [[nodiscard]] static Cloud split(GltfRepacker& repacker, const gltf::GltfDocument3D& document, const gltf::GltfMesh3D::Primitive& primitive, core::Json& written);

    // The elements of an attribute for the vertices of the points in their new order.
    [[nodiscard]] static GltfRepacker::Data reorder(GltfRepacker::Data data, std::span<const std::uint32_t> vertices);
    [[nodiscard]] static GltfRepacker::Data shrink(const gltf::GltfMesh3D::Attribute& attribute, GltfRepacker::Data data);
};

} // namespace haylen::tools::model
