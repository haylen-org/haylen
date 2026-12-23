#include "haylen/3d/procedural/SurfaceExtraction3D.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

namespace haylen::procedural3d {

// Walks the cells layer by layer and shares each vertex between the cells around its edge, which it finds in the edges of the two planes of samples around the layer.
class SurfaceExtraction3D::MarchingCubes final {
  public:
    MarchingCubes(const DistanceField3D& source, const Cells& range, float value) : field(source), cells(range), level(value), columns(range.end.x - range.first.x + 1) {
        const std::size_t samples = static_cast<std::size_t>(columns) * static_cast<std::size_t>(range.end.y - range.first.y + 1);
        for (std::vector<Edges>& plane : planes) {
            plane.assign(samples, kNoEdges);
        }
    }

    [[nodiscard]] Geometry3D build() {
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
        return std::move(geometry);
    }

  private:
    static constexpr std::uint32_t kNoVertex = std::numeric_limits<std::uint32_t>::max();
    static constexpr int kCorners = 8;
    static constexpr int kEdges = 12;

    // The vertices on the edges that leave a sample along each axis.
    using Edges = std::array<std::uint32_t, 3>;
    static constexpr Edges kNoEdges{kNoVertex, kNoVertex, kNoVertex};

    // The corners of a cell carry their steps along x, y and z in their three bits. An edge runs from its corner along its axis.
    struct Edge {
        int corner = 0;
        int axis = 0;
    };

    // The corners of the six faces of a cell, each in the order that runs counter-clockwise seen from outside the cell.
    static constexpr std::array<std::array<int, 4>, 6> kFaces{{{0, 4, 6, 2}, {1, 3, 7, 5}, {0, 1, 5, 4}, {2, 6, 7, 3}, {0, 2, 3, 1}, {4, 5, 7, 6}}};

    // The edges that the triangles of a cell take, three for each triangle, for one choice of the corners inside the solid.
    struct Case {
        std::array<std::uint8_t, 36> edges{};
        int count = 0;
    };

    [[nodiscard]] static constexpr int findEdge(int from, int to) {
        const int axis = (from ^ to) == 1 ? 0 : ((from ^ to) == 2 ? 1 : 2);
        return axis * 4 + getPlaceOnAxis(std::min(from, to), axis);
    }

    // The place of a corner among the four that start an edge along the axis.
    [[nodiscard]] static constexpr int getPlaceOnAxis(int corner, int axis) {
        const int x = corner & 1;
        const int y = (corner >> 1) & 1;
        const int z = (corner >> 2) & 1;
        if (axis == 0) {
            return y + z * 2;
        }

        return axis == 1 ? x + z * 2 : x + y * 2;
    }

    [[nodiscard]] static constexpr Edge getEdge(int edge) {
        const int axis = edge / 4;
        for (int corner = 0; corner < kCorners; ++corner) {
            if (((corner >> axis) & 1) == 0 && getPlaceOnAxis(corner, axis) == edge % 4) {
                return {corner, axis};
            }
        }

        return {};
    }

    // The surface crosses each face of a cell in lines that part the corners inside the solid from the others. Every run of inside corners around the face takes a line of its own, a rule that both cells of the face follow, so their triangles meet without a crack. The lines of the six faces join into loops, and each loop becomes a fan of triangles.
    [[nodiscard]] static constexpr Case makeCase(unsigned inside) {
        std::array<int, kEdges> next{};
        next.fill(-1);
        for (const std::array<int, 4>& face : kFaces) {
            for (std::size_t side = 0; side < 4; ++side) {
                const int corner = face[side];
                const int previous = face[(side + 3) % 4];
                if (((inside >> corner) & 1U) == 0 || ((inside >> previous) & 1U) != 0) {
                    continue;
                }

                std::size_t last = side;
                while (((inside >> face[(last + 1) % 4]) & 1U) != 0) {
                    ++last;
                }
                next[static_cast<std::size_t>(findEdge(previous, corner))] = findEdge(face[last % 4], face[(last + 1) % 4]);
            }
        }

        Case result;
        for (int start = 0; start < kEdges; ++start) {
            if (next[static_cast<std::size_t>(start)] < 0) {
                continue;
            }

            int second = std::exchange(next[static_cast<std::size_t>(start)], -1);
            int third = std::exchange(next[static_cast<std::size_t>(second)], -1);
            while (third != start) {
                for (const int edge : {start, second, third}) {
                    result.edges[static_cast<std::size_t>(result.count++)] = static_cast<std::uint8_t>(edge);
                }

                second = third;
                third = std::exchange(next[static_cast<std::size_t>(second)], -1);
            }
        }

        return result;
    }

    [[nodiscard]] static constexpr std::array<Case, 256> makeCases() {
        std::array<Case, 256> cases{};
        for (unsigned inside = 0; inside < cases.size(); ++inside) {
            cases[inside] = makeCase(inside);
        }

        return cases;
    }

    [[nodiscard]] static constexpr std::array<Edge, kEdges> makeEdges() {
        std::array<Edge, kEdges> edges{};
        for (int edge = 0; edge < kEdges; ++edge) {
            edges[static_cast<std::size_t>(edge)] = getEdge(edge);
        }

        return edges;
    }

    void addCell(int x, int y, int z) {
        static constexpr std::array<Case, 256> kCases = makeCases();
        static constexpr std::array<Edge, kEdges> kEdgeList = makeEdges();
        unsigned inside = 0;
        for (int corner = 0; corner < kCorners; ++corner) {
            const float distance = field.getSample(x + (corner & 1), y + ((corner >> 1) & 1), z + ((corner >> 2) & 1));
            inside |= (distance < level ? 1U : 0U) << corner;
        }

        const Case& shape = kCases[inside];
        for (int triangle = 0; triangle < shape.count; triangle += 3) {
            std::array<std::uint32_t, 3> vertices{};
            for (std::size_t corner = 0; corner < 3; ++corner) {
                const Edge& edge = kEdgeList[shape.edges[static_cast<std::size_t>(triangle) + corner]];
                vertices[corner] = findVertex(x + (edge.corner & 1), y + ((edge.corner >> 1) & 1), z + ((edge.corner >> 2) & 1), edge.axis, z);
            }

            addTriangle(geometry, vertices);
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

    [[nodiscard]] std::uint32_t addVertex(const spatial3d::Cell& from, const spatial3d::Cell& to) {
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

    const DistanceField3D& field;
    Cells cells;
    float level;
    int columns;
    std::array<std::vector<Edges>, 2> planes{};
    Geometry3D geometry{};
};

// Puts a vertex in the middle of the crossings of each cell and a quad around each edge that the surface crosses, between the vertices of the four cells around it. The cells before the region give the quads of its first edges their other vertices, so regions side by side share no quad and leave no gap.
class SurfaceExtraction3D::SurfaceNets final {
  public:
    SurfaceNets(const DistanceField3D& source, const Cells& range, float value) : field(source), region(range), cells(range), level(value) {
        const Cells all = source.getCells();
        cells.first = {std::max(range.first.x - 1, all.first.x), std::max(range.first.y - 1, all.first.y), std::max(range.first.z - 1, all.first.z)};
        columns = cells.end.x - cells.first.x;
        for (std::vector<std::uint32_t>& layer : layers) {
            layer.assign(static_cast<std::size_t>(columns) * static_cast<std::size_t>(cells.end.y - cells.first.y), kNoVertex);
        }
    }

    [[nodiscard]] Geometry3D build() {
        for (int z = cells.first.z; z < cells.end.z; ++z) {
            std::swap(layers[0], layers[1]);
            for (int y = cells.first.y; y < cells.end.y; ++y) {
                for (int x = cells.first.x; x < cells.end.x; ++x) {
                    layers[1][getIndex(x, y)] = addVertex(x, y, z);
                }
            }

            if (z >= region.first.z) {
                addQuads(z);
            }
        }

        geometry.completeNormals();
        return std::move(geometry);
    }

  private:
    static constexpr std::uint32_t kNoVertex = std::numeric_limits<std::uint32_t>::max();
    static constexpr std::size_t kCorners = 8;

    [[nodiscard]] std::size_t getIndex(int x, int y) const noexcept {
        return static_cast<std::size_t>(y - cells.first.y) * static_cast<std::size_t>(columns) + static_cast<std::size_t>(x - cells.first.x);
    }

    [[nodiscard]] static math::Vec3 getStep(std::size_t corner) noexcept {
        return {static_cast<float>(corner & 1U), static_cast<float>((corner >> 1U) & 1U), static_cast<float>((corner >> 2U) & 1U)};
    }

    [[nodiscard]] std::uint32_t addVertex(int x, int y, int z) {
        std::array<float, kCorners> distances{};
        std::size_t inside = 0;
        for (std::size_t corner = 0; corner < kCorners; ++corner) {
            distances[corner] = field.getSample(x + static_cast<int>(corner & 1U), y + static_cast<int>((corner >> 1U) & 1U), z + static_cast<int>((corner >> 2U) & 1U)) - level;
            inside += distances[corner] < 0.0F ? 1 : 0;
        }

        if (inside == 0 || inside == kCorners) {
            return kNoVertex;
        }

        const math::Vec3 middle = findMiddle(distances);
        const math::Vec3 gradient = findGradient(distances, middle);
        geometry.positions.push_back(field.getPlace(x, y, z) + middle * field.getOptions().spacing);
        geometry.normals.push_back(gradient.isZero() ? gradient : gradient.getNormalized());
        if (field.hasColors()) {
            geometry.colors.push_back(findColor(x, y, z, distances));
        }

        return static_cast<std::uint32_t>(geometry.positions.size() - 1);
    }

    // The mean of the places where the surface crosses the edges of the cell, from 0 to 1 along each axis.
    [[nodiscard]] static math::Vec3 findMiddle(const std::array<float, kCorners>& distances) noexcept {
        math::Vec3 sum{};
        int crossings = 0;
        for (std::size_t corner = 0; corner < kCorners; ++corner) {
            for (const std::size_t axis : {1U, 2U, 4U}) {
                const std::size_t other = corner | axis;
                if (other == corner || (distances[corner] < 0.0F) == (distances[other] < 0.0F)) {
                    continue;
                }

                sum += math::Vec3::lerp(getStep(corner), getStep(other), distances[corner] / (distances[corner] - distances[other]));
                ++crossings;
            }
        }

        return sum / static_cast<float>(crossings);
    }

    // The slope of the distances blended between the corners, which points out of the solid.
    [[nodiscard]] static math::Vec3 findGradient(const std::array<float, kCorners>& distances, math::Vec3 place) noexcept {
        math::Vec3 gradient{};
        for (std::size_t corner = 0; corner < kCorners; ++corner) {
            const math::Vec3 step = getStep(corner);
            const math::Vec3 share{step.x > 0.0F ? place.x : 1.0F - place.x, step.y > 0.0F ? place.y : 1.0F - place.y, step.z > 0.0F ? place.z : 1.0F - place.z};
            gradient.x += (step.x * 2.0F - 1.0F) * share.y * share.z * distances[corner];
            gradient.y += (step.y * 2.0F - 1.0F) * share.x * share.z * distances[corner];
            gradient.z += (step.z * 2.0F - 1.0F) * share.x * share.y * distances[corner];
        }

        return gradient;
    }

    // The mean color of the corners inside the solid.
    [[nodiscard]] math::Color findColor(int x, int y, int z, const std::array<float, kCorners>& distances) const noexcept {
        math::Color sum = math::Color::transparent();
        float count = 0.0F;
        for (std::size_t corner = 0; corner < kCorners; ++corner) {
            if (distances[corner] >= 0.0F) {
                continue;
            }

            const math::Color color = field.getColor(x + static_cast<int>(corner & 1U), y + static_cast<int>((corner >> 1U) & 1U), z + static_cast<int>((corner >> 2U) & 1U));
            sum = {sum.r + color.r, sum.g + color.g, sum.b + color.b, sum.a + color.a};
            count += 1.0F;
        }

        return {sum.r / count, sum.g / count, sum.b / count, sum.a / count};
    }

    // Adds the quads around the edges that leave the samples of a layer of the region. An edge on the rim of the field has no four cells around it.
    void addQuads(int z) {
        for (int y = region.first.y; y < region.end.y; ++y) {
            for (int x = region.first.x; x < region.end.x; ++x) {
                const bool isInside = field.getSample(x, y, z) < level;
                const bool hasLeft = x > cells.first.x;
                const bool hasBelow = y > cells.first.y;
                const bool hasBack = z > cells.first.z;
                if (hasBelow && hasBack && isInside != (field.getSample(x + 1, y, z) < level)) {
                    addQuad({layers[0][getIndex(x, y - 1)], layers[0][getIndex(x, y)], layers[1][getIndex(x, y)], layers[1][getIndex(x, y - 1)]}, !isInside);
                }
                if (hasLeft && hasBack && isInside != (field.getSample(x, y + 1, z) < level)) {
                    addQuad({layers[0][getIndex(x - 1, y)], layers[1][getIndex(x - 1, y)], layers[1][getIndex(x, y)], layers[0][getIndex(x, y)]}, !isInside);
                }
                if (hasLeft && hasBelow && isInside != (field.getSample(x, y, z + 1) < level)) {
                    addQuad({layers[1][getIndex(x - 1, y - 1)], layers[1][getIndex(x, y - 1)], layers[1][getIndex(x, y)], layers[1][getIndex(x - 1, y)]}, !isInside);
                }
            }
        }
    }

    // The corners run counter-clockwise seen from the end of the edge, and the quad splits along its shorter diagonal.
    void addQuad(std::array<std::uint32_t, 4> corners, bool isReversed) {
        if (isReversed) {
            std::swap(corners[1], corners[3]);
        }

        const float first = math::Vec3::distanceSquared(geometry.positions[corners[0]], geometry.positions[corners[2]]);
        const float second = math::Vec3::distanceSquared(geometry.positions[corners[1]], geometry.positions[corners[3]]);
        const std::size_t start = first <= second ? 0 : 1;
        addTriangle(geometry, {corners[start], corners[start + 1], corners[start + 2]});
        addTriangle(geometry, {corners[start], corners[start + 2], corners[(start + 3) % 4]});
    }

    const DistanceField3D& field;
    Cells region;
    Cells cells;
    float level;
    int columns = 0;
    std::array<std::vector<std::uint32_t>, 2> layers{};
    Geometry3D geometry{};
};

void SurfaceExtraction3D::addTriangle(Geometry3D& geometry, const std::array<std::uint32_t, 3>& vertices) {
    const math::Vec3 first = geometry.positions[vertices[0]];
    const math::Vec3 second = geometry.positions[vertices[1]];
    const math::Vec3 third = geometry.positions[vertices[2]];
    if (first != second && second != third && third != first) {
        geometry.indices.insert(geometry.indices.end(), vertices.begin(), vertices.end());
    }
}

Geometry3D SurfaceExtraction3D::extract(const DistanceField3D& field, const Options& options) {
    if (!std::isfinite(options.level)) {
        throw std::invalid_argument("The level of the surface of a distance field must be finite.");
    }

    const std::optional<Cells> cells = options.region ? field.findCells(*options.region) : field.getCells();
    if (!cells) {
        return {};
    }

    if (options.method == Method::MarchingCubes) {
        return MarchingCubes(field, *cells, options.level).build();
    }

    return SurfaceNets(field, *cells, options.level).build();
}

} // namespace haylen::procedural3d
