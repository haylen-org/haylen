#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <vector>

#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::tools::model {

// Tells which points of a mesh, placed in a scene, the texels of its lightmap stand for. Each texel holds up to four points, spread over it, on the triangles that cover them. A texel that no triangle covers but that a filter reads along the edge of a chart stands for the nearest point of that chart. A chart is a part of the mesh whose triangles hang together in the lightmap.
class LightmapTexels final {
  public:
    static constexpr std::size_t kPoints = 4;
    static constexpr std::uint32_t kNoChart = std::numeric_limits<std::uint32_t>::max();

    // A point of the mesh in the scene, with its smooth normal and that of the flat side of its triangle. The point of a smooth mesh lies on the round surface that its normals describe, so the flat triangles of a ball throw no shadow on each other.
    struct Surface {
        math::Vec3 point{};
        math::Vec3 normal{};
        math::Vec3 flat{};

        // The direction in which the first coordinate of the lightmap grows along the surface, and the one across it on the side where the second coordinate falls, which stand upright on each other and on the smooth normal. Both are zero where the coordinates of the triangle span nothing.
        math::Vec3 across{};
        math::Vec3 up{};
    };

    // Takes a mesh with lightmap coordinates from 0 to 1 and a matrix whose determinant is not 0. The mesh outlives the texels.
    LightmapTexels(const graphics3d::MeshData3D& data, const math::Mat4& place, int columns, int rows);

    [[nodiscard]] int getWidth() const noexcept {
        return width;
    }
    [[nodiscard]] int getHeight() const noexcept {
        return height;
    }

    // The chart of a texel, or `kNoChart` for a texel that no filter reads.
    [[nodiscard]] std::uint32_t getChart(std::size_t texel) const noexcept;

    // Whether two charts lie so close that a filter reads the light of one along the edge of the other.
    [[nodiscard]] bool hasCloseCharts() const noexcept;

    // Writes the points of a texel and returns how many it has.
    [[nodiscard]] std::size_t collect(std::size_t texel, std::array<Surface, kPoints>& surfaces) const;

  private:
    static constexpr std::uint32_t kNone = std::numeric_limits<std::uint32_t>::max();

    // The places of the points inside a texel, no two of which share a column or a row.
    static constexpr std::array<math::Vec2, kPoints> kPlaces{{{0.375F, 0.125F}, {0.875F, 0.375F}, {0.125F, 0.625F}, {0.625F, 0.875F}}};

    // How far outside a chart, in texels from the middle of a texel, a filter that blends neighbors reads.
    static constexpr float kReach = 1.5F;

    // The free texels between two charts that keep them apart for the cubic filter, which reads two texels to each side.
    static constexpr int kFree = 3;

    void joinCharts();
    void cover(std::uint32_t triangle);
    void surround(std::uint32_t triangle, std::vector<float>& distances);

    // The chart that covers a point of the texel, or `kNoChart` for a texel outside every triangle.
    [[nodiscard]] std::uint32_t getCovering(int column, int row) const noexcept;
    [[nodiscard]] std::array<math::Vec2, 3> getCorners(std::uint32_t triangle) const noexcept;

    // The shares of the corners at a place, or nothing for a place outside the triangle.
    [[nodiscard]] static std::optional<math::Vec3> getShares(const std::array<math::Vec2, 3>& corners, math::Vec2 place) noexcept;

    // The shares of the corners at the point of the triangle nearest to a place outside it.
    [[nodiscard]] static math::Vec3 getNearestShares(const std::array<math::Vec2, 3>& corners, math::Vec2 place) noexcept;
    [[nodiscard]] Surface makeSurface(std::uint32_t triangle, math::Vec3 shares) const;

    // Gives a surface the directions of the lightmap, as the shader of the surfaces finds them from what a pixel covers.
    void setFrame(Surface& surface, std::uint32_t triangle) const;

    const graphics3d::MeshData3D& mesh;
    int width = 0;
    int height = 0;
    std::vector<math::Vec3> positions;
    std::vector<math::Vec3> normals;

    // The side that the flat normals turn to, since a matrix that mirrors turns every triangle around.
    float side = 1.0F;

    // The chart of each triangle.
    std::vector<std::uint32_t> charts;

    // The triangles at the points of each texel, and whether the first of them only lies near a texel that nothing covers.
    std::vector<std::uint32_t> triangles;
    std::vector<bool> outside;
};

} // namespace haylen::tools::model
