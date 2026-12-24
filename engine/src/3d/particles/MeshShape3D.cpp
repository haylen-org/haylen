#include "haylen/3d/particles/MeshShape3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <map>
#include <numeric>
#include <stdexcept>
#include <tuple>
#include <utility>

#include "haylen/3d/animation/Pose3D.hpp"
#include "haylen/3d/animation/Skin3D.hpp"
#include "haylen/3d/animation/Skinning3D.hpp"
#include "haylen/3d/spatial/MeshBvh3D.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Ray3D.hpp"

namespace haylen::particles3d {

MeshShape3D::MeshShape3D(const graphics3d::MeshData3D& mesh, const Options& options, const animation3d::SkinWeights3D* skinWeights) {
    if (options.volumeSegments == 0 || options.volumeSegments > kMaxVolumeSegments || !(options.edgeAngle >= 0.0F && options.edgeAngle <= math::Math::kPi)) {
        throw std::invalid_argument(std::format("The shape of a mesh needs from 1 to {} volume segments and an edge angle from 0 to pi radians.", kMaxVolumeSegments));
    }

    mesh.validate();
    prepareSurface(mesh);
    if (skinWeights != nullptr) {
        weights = *skinWeights;
    } else if (!mesh.joints.empty()) {
        std::vector<std::uint16_t> joints;
        std::vector<float> shares;
        for (std::size_t vertex = 0; vertex < mesh.joints.size(); ++vertex) {
            joints.insert(joints.end(), mesh.joints[vertex].begin(), mesh.joints[vertex].end());
            const math::Vec4 share = mesh.weights[vertex];
            shares.insert(shares.end(), {share.x, share.y, share.z, share.w});
        }

        const std::size_t jointCount = std::size_t{*std::ranges::max_element(joints)} + 1;
        weights.emplace(4, std::move(joints), std::move(shares), jointCount);
    }

    if (weights && weights->getVertexCount() != restPositions.size()) {
        throw std::invalid_argument("The skin of the shape of a mesh needs weights for each vertex of the mesh.");
    }

    if (isClosed()) {
        prepareVolume(options.volumeSegments);
    }

    prepareEdges(options.edgeAngle);
}

void MeshShape3D::prepareSurface(const graphics3d::MeshData3D& mesh) {
    restPositions = mesh.positions;
    positions = mesh.positions;
    float total = 0.0F;
    for (const graphics3d::MeshData3D::Submesh& submesh : mesh.getSubmeshes()) {
        for (std::uint32_t corner = submesh.firstIndex; corner + 2 < submesh.firstIndex + submesh.indexCount; corner += 3) {
            const Triangle triangle{mesh.getCorner(corner), mesh.getCorner(corner + 1), mesh.getCorner(corner + 2)};
            const math::Vec3 from = positions[triangle[0]];
            const float area = math::Vec3::cross(positions[triangle[1]] - from, positions[triangle[2]] - from).getLength() * 0.5F;
            if (area > 0.0F) {
                total += area;
                triangles.push_back(triangle);
                areas.push_back(total);
            }
        }
    }

    if (triangles.empty() || !std::isfinite(total)) {
        throw std::invalid_argument("The shape of a mesh needs at least one triangle with an area.");
    }

    restNormals = mesh.normals;
    if (restNormals.empty()) {
        restNormals.resize(positions.size());
        for (std::uint32_t triangle = 0; triangle < triangles.size(); ++triangle) {
            for (const std::uint32_t vertex : triangles[triangle]) {
                restNormals[vertex] += getFaceNormal(triangle);
            }
        }
    }

    normals = restNormals;
}

std::vector<std::uint32_t> MeshShape3D::findSharedVertices() const {
    std::vector<std::uint32_t> order(restPositions.size());
    std::iota(order.begin(), order.end(), 0U);
    // clang-format off
    std::ranges::sort(order, [this](std::uint32_t lhs, std::uint32_t rhs) {
        const math::Vec3 first = restPositions[lhs];
        const math::Vec3 second = restPositions[rhs];
        return std::tie(first.x, first.y, first.z, lhs) < std::tie(second.x, second.y, second.z, rhs);
    });
    // clang-format on
    std::vector<std::uint32_t> shared(restPositions.size());
    for (std::size_t place = 0; place < order.size(); ++place) {
        const bool same = place > 0 && restPositions[order[place]] == restPositions[order[place - 1]];
        shared[order[place]] = same ? shared[order[place - 1]] : order[place];
    }

    return shared;
}

// A mesh is closed when every edge has as many triangles that run along it one way as the other way.
bool MeshShape3D::isClosed() const {
    const std::vector<std::uint32_t> shared = findSharedVertices();
    std::map<std::pair<std::uint32_t, std::uint32_t>, int> balance;
    for (const Triangle& triangle : triangles) {
        for (std::size_t side = 0; side < 3; ++side) {
            const std::uint32_t from = shared[triangle[side]];
            const std::uint32_t to = shared[triangle[(side + 1) % 3]];
            if (from != to) {
                balance[std::minmax(from, to)] += from < to ? 1 : -1;
            }
        }
    }

    return std::ranges::all_of(balance, [](const auto& edge) { return edge.second == 0; });
}

// Segments that enter the surface evenly, tilted from its normal by the law of cosines, cross the inside evenly, so a point drawn along one by its length is an even point of the volume, whatever the form of the mesh.
void MeshShape3D::prepareVolume(std::size_t count) {
    std::vector<float> vertices;
    vertices.reserve(positions.size() * 3);
    math::Vec3 lowest = positions.front();
    math::Vec3 highest = positions.front();
    for (const math::Vec3 position : positions) {
        vertices.insert(vertices.end(), {position.x, position.y, position.z});
        lowest = math::Vec3::min(lowest, position);
        highest = math::Vec3::max(highest, position);
    }

    std::vector<std::uint32_t> indices;
    indices.reserve(triangles.size() * 3);
    for (const Triangle& triangle : triangles) {
        indices.insert(indices.end(), triangle.begin(), triangle.end());
    }

    const spatial3d::MeshBvh3D tree(std::move(vertices), std::move(indices));
    const float reach = (highest - lowest).getLength();
    const float gap = reach * 1e-5F;
    math::Random random;
    float total = 0.0F;
    segments.reserve(count);
    depths.reserve(count);
    for (std::size_t drawn = 0; drawn < count; ++drawn) {
        const SurfacePoint from = pickPoint(random);
        const math::Vec3 inward = -getFaceNormal(from.triangle);
        const math::Vec3 leaning = inward + random.onSphere();
        if (leaning.getLengthSquared() < 1e-8F) {
            continue;
        }

        const math::Vec3 direction = leaning.getNormalized();
        const math::Vec3 start = getPlace(from).position + direction * gap;
        const std::optional<spatial3d::MeshBvh3D::Hit> hit = tree.raycast({.origin = start, .direction = direction, .length = reach});
        if (!hit || hit->front || hit->distance <= 0.0F) {
            continue;
        }

        total += hit->distance;
        segments.push_back({.from = from, .to = {.triangle = hit->triangle, .weights = hit->barycentric}});
        depths.push_back(total);
    }
}

void MeshShape3D::prepareEdges(float angle) {
    const std::vector<std::uint32_t> shared = findSharedVertices();
    std::map<std::pair<std::uint32_t, std::uint32_t>, Edge> found;
    for (std::uint32_t triangle = 0; triangle < triangles.size(); ++triangle) {
        for (std::size_t side = 0; side < 3; ++side) {
            const std::uint32_t from = triangles[triangle][side];
            const std::uint32_t to = triangles[triangle][(side + 1) % 3];
            if (shared[from] == shared[to]) {
                continue;
            }

            const auto [entry, added] = found.try_emplace(std::minmax(shared[from], shared[to]), Edge{.from = from, .to = to, .first = triangle, .second = triangle});
            if (!added) {
                entry->second.second = triangle;
            }
        }
    }

    const float threshold = std::cos(angle);
    float total = 0.0F;
    for (const auto& [key, edge] : found) {
        const bool open = edge.first == edge.second;
        if (!open && math::Vec3::dot(getFaceNormal(edge.first), getFaceNormal(edge.second)) > threshold) {
            continue;
        }

        total += math::Vec3::distance(positions[edge.from], positions[edge.to]);
        edges.push_back(edge);
        lengths.push_back(total);
    }
}

void MeshShape3D::setPose(const animation3d::Skin3D& skin, const animation3d::Pose3D& pose) {
    if (!weights) {
        throw std::logic_error("The shape of a mesh without a skin takes no pose.");
    }

    if (skin.getJointCount() < weights->getJointCount()) {
        throw std::invalid_argument(std::format("The mesh of the shape names {} joints, and the skin has {}.", weights->getJointCount(), skin.getJointCount()));
    }

    palette.resize(skin.getJointCount());
    skin.computePalette(pose, palette);
    const std::span<const math::Mat4> used = std::span<const math::Mat4>(palette).first(weights->getJointCount());
    animation3d::Skinning3D::applyLinear(*weights, used, {.positions = restPositions, .normals = restNormals, .skinnedPositions = positions, .skinnedNormals = normals});
    ++poseRevision;
}

void MeshShape3D::append(std::vector<float>& values, math::Vec3 value) {
    values.insert(values.end(), {value.x, value.y, value.z});
}

std::size_t MeshShape3D::write(Part part, std::vector<float>& values) const {
    if (part == Part::Surface) {
        values.insert(values.end(), areas.begin(), areas.end());
        for (const Triangle& triangle : triangles) {
            for (const std::uint32_t vertex : triangle) {
                append(values, positions[vertex]);
            }

            for (const std::uint32_t vertex : triangle) {
                append(values, normals[vertex]);
            }
        }

        return triangles.size();
    }

    if (part == Part::Volume) {
        values.insert(values.end(), depths.begin(), depths.end());
        for (const Segment& segment : segments) {
            const Place from = getPlace(segment.from);
            const Place to = getPlace(segment.to);
            append(values, from.position);
            append(values, to.position);
            append(values, from.normal);
            append(values, to.normal);
        }

        return segments.size();
    }

    values.insert(values.end(), lengths.begin(), lengths.end());
    for (const Edge& edge : edges) {
        const math::Vec3 normal = getEdgeNormal(edge);
        append(values, positions[edge.from]);
        append(values, positions[edge.to]);
        append(values, normal);
        append(values, normal);
    }

    return edges.size();
}

float MeshShape3D::getReach() const noexcept {
    float farthest = 0.0F;
    for (const math::Vec3 position : positions) {
        farthest = std::max(farthest, position.getLengthSquared());
    }

    return std::sqrt(farthest);
}

math::Vec3 MeshShape3D::getFaceNormal(std::uint32_t triangle) const noexcept {
    const Triangle& corners = triangles[triangle];
    const math::Vec3 from = positions[corners[0]];
    const math::Vec3 face = math::Vec3::cross(positions[corners[1]] - from, positions[corners[2]] - from);
    const float length = face.getLength();
    return length > 0.0F ? face / length : math::Vec3::up();
}

MeshShape3D::Place MeshShape3D::getPlace(const SurfacePoint& point) const noexcept {
    const Triangle& corners = triangles[point.triangle];
    const math::Vec3 share = point.weights;
    const math::Vec3 normal = normals[corners[0]] * share.x + normals[corners[1]] * share.y + normals[corners[2]] * share.z;
    const float length = normal.getLength();
    return {
        .position = positions[corners[0]] * share.x + positions[corners[1]] * share.y + positions[corners[2]] * share.z,
        .normal = length > 1e-6F ? normal / length : getFaceNormal(point.triangle),
    };
}

std::size_t MeshShape3D::pickWeighted(std::span<const float> sums, math::Random& random) noexcept {
    const float target = random.range(0.0F, sums.back());
    const auto found = std::ranges::upper_bound(sums, target);
    return std::min(static_cast<std::size_t>(found - sums.begin()), sums.size() - 1);
}

MeshShape3D::SurfacePoint MeshShape3D::pickPoint(math::Random& random) const noexcept {
    const std::size_t triangle = pickWeighted(areas, random);
    float first = random.nextFloat();
    float second = random.nextFloat();
    if (first + second > 1.0F) {
        first = 1.0F - first;
        second = 1.0F - second;
    }

    return {.triangle = static_cast<std::uint32_t>(triangle), .weights = {1.0F - first - second, first, second}};
}

MeshShape3D::Place MeshShape3D::pickSurface(math::Random& random) const noexcept {
    return getPlace(pickPoint(random));
}

MeshShape3D::Place MeshShape3D::pickVolume(math::Random& random) const noexcept {
    const Segment& segment = segments[pickWeighted(depths, random)];
    const float share = random.nextFloat();
    const Place from = getPlace(segment.from);
    const Place to = getPlace(segment.to);
    return {.position = math::Vec3::lerp(from.position, to.position, share), .normal = share < 0.5F ? from.normal : to.normal};
}

math::Vec3 MeshShape3D::getEdgeNormal(const Edge& edge) const noexcept {
    const math::Vec3 normal = getFaceNormal(edge.first) + getFaceNormal(edge.second);
    const float length = normal.getLength();
    return length > 1e-6F ? normal / length : getFaceNormal(edge.first);
}

MeshShape3D::Place MeshShape3D::pickEdge(math::Random& random) const noexcept {
    const Edge& edge = edges[pickWeighted(lengths, random)];
    return {.position = math::Vec3::lerp(positions[edge.from], positions[edge.to], random.nextFloat()), .normal = getEdgeNormal(edge)};
}

} // namespace haylen::particles3d
