#include "haylen/3d/graphics/OccluderMesh3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <stdexcept>
#include <tuple>
#include <utility>

#include "haylen/3d/graphics/MeshTools3D.hpp"

namespace haylen::graphics3d {

std::shared_ptr<const OccluderMesh3D> OccluderMesh3D::create(const MeshData3D& mesh, const Options& options) {
    mesh.validate();
    if (options.triangles < 1 || options.triangles > kMaxTriangles) {
        throw std::invalid_argument(std::format("An occluder mesh aims for 1 to {} triangles, but {} were asked for.", kMaxTriangles, options.triangles));
    }
    if (!(std::isfinite(options.maxError) && options.maxError >= 0.0F)) {
        throw std::invalid_argument("The error of an occluder mesh must be a finite number of 0 or more.");
    }

    // The positions alone decide what hides, so the vertices that attributes split join again and every submesh of the first level counts.
    MeshData3D shape;
    shape.positions = mesh.positions;
    for (const MeshData3D::Submesh& submesh : mesh.getSubmeshes()) {
        for (std::uint32_t corner = 0; corner < submesh.indexCount; ++corner) {
            shape.indices.push_back(mesh.getCorner(submesh.firstIndex + corner));
        }
    }

    shape.recomputeBounds();
    shape = MeshTools3D::reindex(shape);
    shape.removeDegenerateTriangles();
    if (shape.indices.empty()) {
        throw std::invalid_argument("An occluder needs a mesh with triangles that have an area.");
    }

    const OccluderMesh3D whole(shape.positions, shape.indices);
    if (whole.getTriangleCount() > options.triangles) {
        const math::Vec3 size = shape.box.max - shape.box.min;
        const float extent = std::max({size.x, size.y, size.z});
        const float ratio = static_cast<float>(options.triangles) / static_cast<float>(whole.getTriangleCount());
        const bool solid = whole.closed && whole.getVolume() > 0.0;
        float error = extent * (solid ? options.maxError : kFlatError);
        for (int attempt = 0; attempt < kAttempts; ++attempt, error *= 0.5F) {
            MeshTools3D::Simplified simplified = MeshTools3D::simplify(shape, {.ratio = ratio, .maxError = error, .absoluteError = true, .lockBorder = !whole.closed});
            if (!solid || shrink(simplified.mesh, simplified.error * kShrinkShare)) {
                shape = std::move(simplified.mesh);
                break;
            }
        }
    }

    const std::size_t count = shape.indices.size() / 3;
    if (count > kMaxTriangles) {
        throw std::invalid_argument(std::format("An occluder takes at most {} triangles, but the mesh keeps {} within its error. Give the occluder a larger error or a simpler mesh.", kMaxTriangles, count));
    }

    return std::shared_ptr<const OccluderMesh3D>(new OccluderMesh3D(std::move(shape.positions), std::move(shape.indices)));
}

const std::shared_ptr<const OccluderMesh3D>& OccluderMesh3D::getSquare() {
    static const auto* const square = new std::shared_ptr<const OccluderMesh3D>(new OccluderMesh3D({{-0.5F, -0.5F, 0.0F}, {0.5F, -0.5F, 0.0F}, {0.5F, 0.5F, 0.0F}, {-0.5F, 0.5F, 0.0F}}, {0, 1, 2, 0, 2, 3}));
    return *square;
}

OccluderMesh3D::OccluderMesh3D(std::vector<math::Vec3> points, std::vector<std::uint32_t> corners) : positions(std::move(points)), indices(std::move(corners)), bounds(MeshData3D::computeBounds(positions).second) {
    findEdges();
}

// The sides of one edge lie next to each other once sorted, and only two sides that run in opposite ways join their triangles.
void OccluderMesh3D::findEdges() {
    std::vector<Side> sides;
    sides.reserve(indices.size());
    for (std::uint32_t corner = 0; corner < indices.size(); ++corner) {
        const std::uint32_t triangle = corner / 3;
        const std::uint32_t start = indices[corner];
        const std::uint32_t end = indices[triangle * 3 + (corner + 1) % 3];
        sides.push_back({.low = std::min(start, end), .high = std::max(start, end), .triangle = triangle, .forward = start < end});
    }

    // clang-format off
    std::ranges::sort(sides, {}, [](const Side& side) { return std::tuple(side.low, side.high, side.triangle); });
    // clang-format on
    closed = true;
    for (std::size_t first = 0; first < sides.size();) {
        std::size_t end = first + 1;
        while (end < sides.size() && sides[end].low == sides[first].low && sides[end].high == sides[first].high) {
            ++end;
        }

        if (end - first == 2 && sides[first].forward != sides[first + 1].forward) {
            edges.push_back({.start = sides[first].low, .end = sides[first].high, .first = sides[first].triangle, .second = sides[first + 1].triangle});
        } else {
            edges.push_back({.start = sides[first].low, .end = sides[first].high, .first = kNoTriangle, .second = kNoTriangle});
            closed = false;
        }

        first = end;
    }
}

double OccluderMesh3D::getVolume() const noexcept {
    double volume = 0.0;
    for (std::size_t corner = 0; corner + 2 < indices.size(); corner += 3) {
        const math::Vec3 a = positions[indices[corner]] - bounds.center;
        const math::Vec3 b = positions[indices[corner + 1]] - bounds.center;
        const math::Vec3 c = positions[indices[corner + 2]] - bounds.center;
        volume += static_cast<double>(math::Vec3::dot(a, math::Vec3::cross(b, c))) / 6.0;
    }

    return volume;
}

// Each vertex moves against the mean normal of its triangles, far enough that every one of them moves by the distance.
bool OccluderMesh3D::shrink(MeshData3D& mesh, float distance) {
    if (distance <= 0.0F) {
        return true;
    }

    std::vector<math::Vec3> faces;
    std::vector<math::Vec3> directions(mesh.positions.size());
    for (std::size_t corner = 0; corner + 2 < mesh.indices.size(); corner += 3) {
        const math::Vec3 a = mesh.positions[mesh.indices[corner]];
        const math::Vec3 span = math::Vec3::cross(mesh.positions[mesh.indices[corner + 1]] - a, mesh.positions[mesh.indices[corner + 2]] - a);
        const math::Vec3 face = span.isZero() ? span : span.getNormalized();
        faces.push_back(face);
        for (std::size_t place = 0; place < 3; ++place) {
            directions[mesh.indices[corner + place]] += face;
        }
    }

    std::vector<float> leasts(mesh.positions.size(), 1.0F);
    for (math::Vec3& direction : directions) {
        direction = direction.isZero() ? direction : direction.getNormalized();
    }

    for (std::size_t corner = 0; corner < mesh.indices.size(); ++corner) {
        const std::uint32_t vertex = mesh.indices[corner];
        if (!faces[corner / 3].isZero()) {
            leasts[vertex] = std::min(leasts[vertex], math::Vec3::dot(directions[vertex], faces[corner / 3]));
        }
    }

    for (std::size_t vertex = 0; vertex < mesh.positions.size(); ++vertex) {
        mesh.positions[vertex] -= directions[vertex] * (distance / std::max(leasts[vertex], 1.0F / kMaxTravel));
    }

    for (std::size_t corner = 0; corner + 2 < mesh.indices.size(); corner += 3) {
        const math::Vec3 a = mesh.positions[mesh.indices[corner]];
        const math::Vec3 face = math::Vec3::cross(mesh.positions[mesh.indices[corner + 1]] - a, mesh.positions[mesh.indices[corner + 2]] - a);
        if (!faces[corner / 3].isZero() && math::Vec3::dot(face, faces[corner / 3]) <= 0.0F) {
            return false;
        }
    }

    return true;
}

} // namespace haylen::graphics3d
