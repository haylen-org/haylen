#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// Builds the geometry that the stencil shadow volumes of a closed mesh extrude: a copy of the three corners of each triangle of its first level of detail with the normal of the triangle, which caps the volume where the light reaches the triangle and caps its far end where it does not, and two triangles between the copies of the two triangles that meet at each edge, which stay flat while both triangles face the same way and stretch into a side of the volume where one faces the light and the other does not. The corners of one place, whatever attributes split them, are one corner of the edges.
class ShadowVolume3D final {
  public:
    // The floats of each vertex, its position and the normal of its triangle.
    static constexpr std::size_t kVertexFloats = 6;

    struct Geometry {
        std::vector<float> vertices;
        std::vector<std::uint32_t> indices;
    };

    // Throws `std::invalid_argument` for a mesh that is not closed, an edge that joins one triangle or more than two, or two triangles that run the same way along their edge.
    [[nodiscard]] static Geometry build(const MeshData3D& data);

  private:
    // The bits of the three coordinates of a position, with a negative zero taken as zero, which one place of the mesh keys.
    struct PlaceKey {
        std::array<std::uint32_t, 3> bits{};

        friend bool operator==(const PlaceKey&, const PlaceKey&) = default;
    };

    struct PlaceHash {
        [[nodiscard]] std::size_t operator()(const PlaceKey& key) const noexcept;
    };

    // Where an edge was first met: the triangle and its corner where the edge starts, the place where it ends, and whether a second triangle took it.
    struct EdgeEntry {
        std::uint32_t triangle = 0;
        std::uint32_t corner = 0;
        std::uint32_t end = 0;
        bool joined = false;
    };

    [[nodiscard]] static PlaceKey makeKey(math::Vec3 position) noexcept;
};

} // namespace haylen::graphics3d
