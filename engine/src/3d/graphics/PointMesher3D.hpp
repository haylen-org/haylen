#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/PointData3D.hpp"

namespace haylen::graphics3d {

// Makes the four vertices of each point that `point3d.glsl` lays on the screen, so the points take any size without a change of the mesh.
class PointMesher3D final {
  public:
    static constexpr std::size_t kPointVertices = 4;
    static constexpr std::size_t kPointIndices = 6;

    // Writes the vertices of the points into data with room for as many points as `capacity`, and the indices of that room. The data went through `validate`.
    static void writeVertices(const PointData3D& data, std::size_t capacity, MeshData3D& mesh);
    static void writeIndices(std::size_t capacity, std::vector<std::uint32_t>& indices);
};

} // namespace haylen::graphics3d
