#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <utility>
#include <vector>

#include "3d/procedural/MarchingCases3D.hpp"
#include "haylen/3d/procedural/DistanceField3D.hpp"
#include "haylen/3d/procedural/Geometry3D.hpp"

namespace haylen::procedural3d {

// Walks the cells layer by layer and shares each vertex between the cells around its edge, which it finds in the edges of the two planes of samples around the layer. The field gives its samples, their places and slopes and, where it has them, their colors, as `DistanceField3D` does.
template <typename Field> class MarchingCubes3D final {
  public:
    MarchingCubes3D(const Field& source, const DistanceField3D::Cells& range, float value, Geometry3D& target) : field(source), cells(range), level(value), columns(range.end.x - range.first.x + 1), geometry(target) {
        const std::size_t samples = static_cast<std::size_t>(columns) * static_cast<std::size_t>(range.end.y - range.first.y + 1);
        for (std::vector<Edges>& plane : planes) {
            plane.assign(samples, kNoEdges);
        }
    }

    // Adds the triangles of the cells to the geometry, which holds none before.
    void build() {
        for (int z = cells.first.z; z < cells.end.z; ++z) {
            for (int y = cells.first.y; y < cells.end.y; ++y) {
                for (int x = cells.first.x; x < cells.end.x; ++x) {
                    addCell(x, y, z);
                }
            }

            std::swap(planes[0], planes[1]);
            std::ranges::fill(planes[1], kNoEdges);
        }

        geometry.completeNormals();
    }

  private:
    static constexpr std::uint32_t kNoVertex = std::numeric_limits<std::uint32_t>::max();

    // The vertices on the edges that leave a sample along each axis.
    using Edges = std::array<std::uint32_t, 3>;
    static constexpr Edges kNoEdges{kNoVertex, kNoVertex, kNoVertex};

    void addCell(int x, int y, int z) {
        unsigned inside = 0;
        for (int corner = 0; corner < MarchingCases3D::kCorners; ++corner) {
            const float distance = field.getSample(x + (corner & 1), y + ((corner >> 1) & 1), z + ((corner >> 2) & 1));
            inside |= (distance < level ? 1U : 0U) << corner;
        }

        const MarchingCases3D::Case& shape = MarchingCases3D::getCases()[inside];
        for (int triangle = 0; triangle < shape.count; triangle += 3) {
            std::array<std::uint32_t, 3> vertices{};
            for (std::size_t corner = 0; corner < 3; ++corner) {
                const MarchingCases3D::Edge& edge = MarchingCases3D::getEdges()[shape.edges[static_cast<std::size_t>(triangle) + corner]];
                vertices[corner] = findVertex(x + (edge.corner & 1), y + ((edge.corner >> 1) & 1), z + ((edge.corner >> 2) & 1), edge.axis, z);
            }

            geometry.addTriangle(vertices);
        }
    }

    [[nodiscard]] std::uint32_t findVertex(int x, int y, int z, int axis, int layer) {
        const std::size_t sample = static_cast<std::size_t>(y - cells.first.y) * static_cast<std::size_t>(columns) + static_cast<std::size_t>(x - cells.first.x);
        std::uint32_t& vertex = planes[static_cast<std::size_t>(z - layer)][sample][static_cast<std::size_t>(axis)];
        if (vertex == kNoVertex) {
            vertex = addVertex({x, y, z}, {x + (axis == 0 ? 1 : 0), y + (axis == 1 ? 1 : 0), z + (axis == 2 ? 1 : 0)});
        }

        return vertex;
    }

    [[nodiscard]] std::uint32_t addVertex(const spatial3d::Cell3D& from, const spatial3d::Cell3D& to) {
        const float start = field.getSample(from.x, from.y, from.z) - level;
        const float end = field.getSample(to.x, to.y, to.z) - level;
        const float share = start / (start - end);
        const math::Vec3 gradient = math::Vec3::lerp(field.getGradient(from.x, from.y, from.z), field.getGradient(to.x, to.y, to.z), share);
        geometry.positions.push_back(math::Vec3::lerp(field.getPlace(from.x, from.y, from.z), field.getPlace(to.x, to.y, to.z), share));
        geometry.normals.push_back(gradient.isZero() ? gradient : gradient.getNormalized());
        if (field.hasColors()) {
            geometry.colors.push_back(math::Color::lerp(field.getColor(from.x, from.y, from.z), field.getColor(to.x, to.y, to.z), share));
        }

        return static_cast<std::uint32_t>(geometry.positions.size() - 1);
    }

    const Field& field;
    DistanceField3D::Cells cells;
    float level;
    int columns;
    std::array<std::vector<Edges>, 2> planes{};
    Geometry3D& geometry;
};

} // namespace haylen::procedural3d
