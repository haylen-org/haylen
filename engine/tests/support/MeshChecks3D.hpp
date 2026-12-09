#pragma once

#include <cstdint>
#include <map>
#include <tuple>

#include "haylen/3d/graphics/MeshData3D.hpp"

namespace haylen::test {

// Measures the solids that the tests of the primitives and the mesh tools make.
class MeshChecks3D final {
  public:
    // The signed volume that the triangles enclose, above 0 where they face out of a closed solid and below 0 where they face into it.
    [[nodiscard]] static float getVolume(const graphics3d::MeshData3D& mesh);

    // Whether every edge between two positions is held by exactly two triangles that run along it in opposite directions, so the solid has no hole, no crack and no face turned against its neighbors. Vertices meet only at the very same position, as the simplifier, the welds and the subdivisions of the mesh tools need them to.
    [[nodiscard]] static bool isClosed(const graphics3d::MeshData3D& mesh);

    [[nodiscard]] static std::size_t getTriangleCount(const graphics3d::MeshData3D& mesh) noexcept;

  private:
    using Key = std::tuple<float, float, float>;

    // The number of the position of the vertex, the same for every vertex at that very position.
    [[nodiscard]] static std::uint32_t keyOf(const graphics3d::MeshData3D& mesh, std::uint32_t vertex, std::map<Key, std::uint32_t>& positions);
};

} // namespace haylen::test
