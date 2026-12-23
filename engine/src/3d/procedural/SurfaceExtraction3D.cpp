#include "haylen/3d/procedural/SurfaceExtraction3D.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

#include "3d/procedural/MarchingCubes3D.hpp"

namespace haylen::procedural3d {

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
            inside += distances[corner] < 0.0F ? 1U : 0U;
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
        geometry.addTriangle({corners[start], corners[start + 1], corners[start + 2]});
        geometry.addTriangle({corners[start], corners[start + 2], corners[(start + 3) % 4]});
    }

    const DistanceField3D& field;
    Cells region;
    Cells cells;
    float level;
    int columns = 0;
    std::array<std::vector<std::uint32_t>, 2> layers{};
    Geometry3D geometry{};
};

Geometry3D SurfaceExtraction3D::extract(const DistanceField3D& field, const Options& options) {
    if (!std::isfinite(options.level)) {
        throw std::invalid_argument("The level of the surface of a distance field must be finite.");
    }

    const std::optional<Cells> cells = options.region ? field.findCells(*options.region) : field.getCells();
    if (!cells) {
        return {};
    }

    if (options.method == Method::MarchingCubes) {
        Geometry3D geometry;
        MarchingCubes3D(field, *cells, options.level, geometry).build();
        return geometry;
    }

    return SurfaceNets(field, *cells, options.level).build();
}

} // namespace haylen::procedural3d
