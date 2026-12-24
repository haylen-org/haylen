#pragma once

#include <cstdint>
#include <span>

#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::tools::model {

// Measures the second texture coordinates of a mesh as those of a lightmap, whose texels each stand for one place of the mesh.
class LightmapCoordinates final {
  public:
    LightmapCoordinates() = delete;

    // Whether the coordinates serve a lightmap as they are: they lie in 0 to 1, no two triangles overlap in them, and no more than slivers of the mesh cover nothing of them.
    [[nodiscard]] static bool isValid(const graphics3d::MeshData3D& mesh);

    // The meters of a placed mesh that the whole range of each coordinate spans, the mean over the triangles by the part of the lightmap that they cover.
    [[nodiscard]] static math::Vec2 getScale(const graphics3d::MeshData3D& mesh, const math::Mat4& place);

    // The area in square meters of a placed mesh.
    [[nodiscard]] static double getArea(const graphics3d::MeshData3D& mesh, const math::Mat4& place);

  private:
    // The side of the grid whose cells find the triangles that overlap.
    static constexpr int kCells = 512;

    // The share of the area of a mesh whose triangles may cover nothing of the lightmap, as slivers do.
    static constexpr double kLostArea = 0.01;

    // Marks the cells whose middles lie inside a triangle, and returns whether another triangle covered one of them before.
    [[nodiscard]] static bool overlaps(math::Vec2 first, math::Vec2 second, math::Vec2 third, std::span<std::uint8_t> covered) noexcept;
};

} // namespace haylen::tools::model
