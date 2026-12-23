#pragma once

#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <vector>

#include "haylen/3d/graphics/LineData3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// Makes the vertices that `line3d.glsl` lays on the screen from the points of lines: eight for each segment, which hold both of its ends and the ways to its neighbors, so the lines take any width without a change of the mesh.
class LineMesher3D final {
  public:
    // The place of no point, for an end without a neighbor.
    static constexpr std::uint32_t kNone = std::numeric_limits<std::uint32_t>::max();
    static constexpr std::size_t kSegmentVertices = 8;
    static constexpr std::size_t kSegmentIndices = 18;

    // A segment by the places of its two ends among the points, with those of the points before and after it on its line.
    struct Segment {
        std::uint32_t from = 0;
        std::uint32_t to = 0;
        std::uint32_t before = kNone;
        std::uint32_t after = kNone;
    };

    // Finds the segments of the lines, passing over the points that repeat the one before them, with a list of places that the next call reuses. The data went through `validate`.
    static void findSegments(const LineData3D& data, std::vector<Segment>& segments, std::vector<std::uint32_t>& places);

    // Writes the vertices of the segments into data with room for as many segments as `capacity`, and the indices of that room.
    static void writeVertices(const LineData3D& data, std::span<const Segment> segments, std::size_t capacity, MeshData3D& mesh);
    static void writeIndices(std::size_t capacity, std::vector<std::uint32_t>& indices);

  private:
    // The number that stands for no neighbor in a direction folded onto an octahedron, whose numbers run from -1 to 1.
    static constexpr float kOpenEnd = 2.0F;

    static void findLine(const LineData3D& data, std::uint32_t begin, std::uint32_t end, std::vector<std::uint32_t>& places, std::vector<Segment>& segments);
    [[nodiscard]] static math::Vec2 fold(const LineData3D& data, std::uint32_t from, std::uint32_t neighbor) noexcept;
};

} // namespace haylen::graphics3d
