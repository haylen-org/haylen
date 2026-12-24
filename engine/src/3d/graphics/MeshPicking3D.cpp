#include "3d/graphics/MeshPicking3D.hpp"

#include <algorithm>
#include <utility>

#include "3d/graphics/MeshDeformation3D.hpp"
#include "haylen/3d/animation/Skin3D.hpp"
#include "haylen/math/Geometry3D.hpp"
#include "haylen/math/RayHit3D.hpp"
#include "haylen/math/Triangle3D.hpp"

namespace haylen::graphics3d {

MeshPicking3D::MeshPicking3D(const MeshData3D& data, std::vector<std::uint32_t> meshCorners, std::span<const MeshData3D::Submesh> submeshes) : positions(data.positions), normals(data.normals), uv0(data.uv0), corners(std::move(meshCorners)) {
    for (std::uint32_t submesh = 0; submesh < submeshes.size(); ++submesh) {
        const MeshData3D::Submesh& range = submeshes[submesh];
        for (std::uint32_t corner = range.firstIndex; corner + 2 < range.firstIndex + range.indexCount; corner += 3) {
            triangleSubmeshes.push_back(submesh);
            triangleCorners.push_back(corner);
        }
    }
}

void MeshPicking3D::setDeformation(const animation3d::SkinWeights3D* skinWeights, const animation3d::MorphTargets3D* morphTargets) {
    if (skinWeights != nullptr) {
        skin = *skinWeights;
    }

    if (morphTargets != nullptr) {
        morphs = *morphTargets;
    }
}

void MeshPicking3D::updateVertices(const MeshData3D& data, std::size_t firstVertex) {
    const auto first = static_cast<std::ptrdiff_t>(firstVertex);
    std::ranges::copy(data.positions, positions.begin() + first);
    std::ranges::copy(data.normals, normals.begin() + first);
    std::ranges::copy(data.uv0, uv0.begin() + first);
    tree.reset();
}

void MeshPicking3D::updateIndices(std::span<const std::uint32_t> values, std::size_t firstIndex) {
    std::ranges::copy(values, corners.begin() + static_cast<std::ptrdiff_t>(firstIndex));
    tree.reset();
}

std::array<std::uint32_t, 3> MeshPicking3D::getVertices(std::size_t triangle) const noexcept {
    const std::uint32_t corner = triangleCorners[triangle];
    return {corners[corner], corners[corner + 1], corners[corner + 2]};
}

void MeshPicking3D::buildTree() {
    std::vector<float> points{};
    points.reserve(positions.size() * 3);
    for (const math::Vec3 position : positions) {
        points.insert(points.end(), {position.x, position.y, position.z});
    }

    std::vector<std::uint32_t> indices{};
    indices.reserve(triangleCorners.size() * 3);
    for (std::size_t triangle = 0; triangle < triangleCorners.size(); ++triangle) {
        const std::array<std::uint32_t, 3> vertices = getVertices(triangle);
        indices.insert(indices.end(), vertices.begin(), vertices.end());
    }

    tree = std::make_unique<spatial3d::MeshBvh3D>(std::move(points), std::move(indices));
}

std::optional<Mesh3D::Hit> MeshPicking3D::raycast(const math::Ray3D& ray) {
    if (!tree) {
        buildTree();
    }

    const std::optional<spatial3d::MeshBvh3D::Hit> found = tree->raycast(ray);
    return found ? std::optional(describe(*found, normals)) : std::nullopt;
}

std::optional<Mesh3D::Hit> MeshPicking3D::raycast(const math::Ray3D& ray, const Mesh3D::Pose& pose) {
    if (!skin && !morphs) {
        return raycast(ray);
    }

    bend(pose);
    std::optional<spatial3d::MeshBvh3D::Hit> nearest;
    for (std::size_t triangle = 0; triangle < triangleCorners.size(); ++triangle) {
        const std::optional<spatial3d::MeshBvh3D::Hit> hit = meetBent(ray, triangle);
        if (hit && (!nearest || hit->distance < nearest->distance)) {
            nearest = hit;
        }
    }

    return nearest ? std::optional(describe(*nearest, posed.normals)) : std::nullopt;
}

void MeshPicking3D::raycastAll(const math::Ray3D& ray, std::vector<Mesh3D::Hit>& hits) {
    if (!tree) {
        buildTree();
    }

    tree->raycastAll(ray, met);
    describeAll(normals, hits);
}

void MeshPicking3D::raycastAll(const math::Ray3D& ray, const Mesh3D::Pose& pose, std::vector<Mesh3D::Hit>& hits) {
    if (!skin && !morphs) {
        raycastAll(ray, hits);
        return;
    }

    bend(pose);
    met.clear();
    for (std::size_t triangle = 0; triangle < triangleCorners.size(); ++triangle) {
        if (const std::optional<spatial3d::MeshBvh3D::Hit> hit = meetBent(ray, triangle)) {
            met.push_back(*hit);
        }
    }

    // The hits stand in the order that the tree of a mesh gives them.
    std::ranges::sort(met, {}, [](const spatial3d::MeshBvh3D::Hit& hit) { return std::pair(hit.distance, hit.triangle); });
    describeAll(posed.normals, hits);
}

void MeshPicking3D::describeAll(std::span<const math::Vec3> shownNormals, std::vector<Mesh3D::Hit>& hits) const {
    hits.clear();
    for (const spatial3d::MeshBvh3D::Hit& hit : met) {
        hits.push_back(describe(hit, shownNormals));
    }
}

std::optional<spatial3d::MeshBvh3D::Hit> MeshPicking3D::meetBent(const math::Ray3D& ray, std::size_t triangle) const {
    const std::array<std::uint32_t, 3> vertices = getVertices(triangle);
    const math::Triangle3D bent{posed.positions[vertices[0]], posed.positions[vertices[1]], posed.positions[vertices[2]]};
    const std::optional<math::RayHit3D> hit = math::Geometry3D::raycast(ray, bent);
    if (!hit) {
        return std::nullopt;
    }

    const bool front = math::Vec3::dot(math::Vec3::cross(bent.b - bent.a, bent.c - bent.a), ray.direction) < 0.0F;
    return spatial3d::MeshBvh3D::Hit{.triangle = static_cast<std::uint32_t>(triangle), .point = hit->point, .normal = hit->normal, .barycentric = bent.getBarycentric(hit->point), .distance = hit->distance, .front = front};
}

bool MeshPicking3D::isReached(const FrustumCut3D& frustum, const Mesh3D::Pose& pose, bool whole) {
    const bool bends = skin || morphs;
    if (bends) {
        bend(pose);
    }

    const std::vector<math::Vec3>& shown = bends ? posed.positions : positions;
    // clang-format off
    const auto getTriangle = [this, &shown](std::size_t triangle) {
        const std::array<std::uint32_t, 3> vertices = getVertices(triangle);
        return math::Triangle3D{shown[vertices[0]], shown[vertices[1]], shown[vertices[2]]};
    };
    // clang-format on
    return frustum.reaches(triangleCorners.size(), getTriangle, whole);
}

// The targets move the vertices before the skin bends them, the order of glTF and of the vertex stages.
void MeshPicking3D::bend(const Mesh3D::Pose& pose) {
    const bool same = posed.bent && posed.dualQuaternions == pose.dualQuaternions && std::ranges::equal(posed.palette, pose.palette) && std::ranges::equal(posed.morphWeights, pose.morphWeights);
    if (same) {
        return;
    }

    // The pose counts as bent only at the end, so weights that the targets refuse are refused again the next time.
    posed.bent = false;
    posed.palette.assign(pose.palette.begin(), pose.palette.end());
    posed.morphWeights.assign(pose.morphWeights.begin(), pose.morphWeights.end());
    posed.dualQuaternions = pose.dualQuaternions;
    posed.positions = positions;
    posed.normals = normals;
    if (morphs) {
        morphs->apply(pose.morphWeights, {.positions = positions, .normals = normals, .morphedPositions = posed.positions, .morphedNormals = posed.normals});
    }

    if (!skin) {
        posed.bent = true;
        return;
    }

    posed.turns.clear();
    for (std::size_t joint = 0; pose.dualQuaternions && joint < skin->getJointCount(); ++joint) {
        posed.turns.push_back(MeshDeformation3D::readTurn(pose.palette.subspan(joint * animation3d::Skin3D::kRowFloats).first<animation3d::Skin3D::kRowFloats>()));
    }

    for (std::size_t vertex = 0; vertex < positions.size(); ++vertex) {
        if (pose.dualQuaternions) {
            bendByDualQuaternions(vertex);
        } else {
            bendByMatrices(vertex);
        }
    }

    posed.bent = true;
}

void MeshPicking3D::bendByMatrices(std::size_t vertex) {
    const std::size_t influences = skin->getInfluenceCount();
    const std::span<const std::uint16_t> joints = skin->getJoints().subspan(vertex * influences, influences);
    const std::span<const float> weights = skin->getWeights().subspan(vertex * influences, influences);
    std::array<float, animation3d::Skin3D::kRowFloats> rows{};
    for (std::size_t place = 0; place < influences; ++place) {
        if (weights[place] == 0.0F) {
            continue;
        }

        const std::span<const float> joint = std::span<const float>(posed.palette).subspan(joints[place] * rows.size(), rows.size());
        for (std::size_t value = 0; value < rows.size(); ++value) {
            rows[value] += joint[value] * weights[place];
        }
    }

    const math::Vec3 x{rows[0], rows[1], rows[2]};
    const math::Vec3 y{rows[4], rows[5], rows[6]};
    const math::Vec3 z{rows[8], rows[9], rows[10]};
    const math::Vec3 position = posed.positions[vertex];
    posed.positions[vertex] = math::Vec3{math::Vec3::dot(x, position) + rows[3], math::Vec3::dot(y, position) + rows[7], math::Vec3::dot(z, position) + rows[11]};
    if (!posed.normals.empty()) {
        const math::Vec3 normal = posed.normals[vertex];
        posed.normals[vertex] = {math::Vec3::dot(x, normal), math::Vec3::dot(y, normal), math::Vec3::dot(z, normal)};
    }
}

// The joints that move the vertex blend on the side of the first of them, as they do on the GPU.
void MeshPicking3D::bendByDualQuaternions(std::size_t vertex) {
    const std::size_t influences = skin->getInfluenceCount();
    const std::span<const std::uint16_t> joints = skin->getJoints().subspan(vertex * influences, influences);
    const std::span<const float> weights = skin->getWeights().subspan(vertex * influences, influences);
    std::array<math::DualQuat, kMostInfluences> parts{};
    std::array<float, kMostInfluences> shares{};
    std::size_t count = 0;
    for (std::size_t place = 0; place < influences; ++place) {
        if (weights[place] != 0.0F) {
            parts[count] = posed.turns[joints[place]];
            shares[count] = weights[place];
            ++count;
        }
    }

    const math::DualQuat turn = math::DualQuat::blend(std::span(parts).first(count), std::span(shares).first(count));
    posed.positions[vertex] = turn.apply(posed.positions[vertex]);
    if (!posed.normals.empty()) {
        posed.normals[vertex] = turn.getRotation().rotate(posed.normals[vertex]);
    }
}

Mesh3D::Hit MeshPicking3D::describe(const spatial3d::MeshBvh3D::Hit& found, std::span<const math::Vec3> shownNormals) const {
    const std::array<std::uint32_t, 3> vertices = getVertices(found.triangle);
    const math::Vec3 weights = found.barycentric;
    Mesh3D::Hit hit{.submesh = triangleSubmeshes[found.triangle], .triangle = triangleCorners[found.triangle] / 3, .point = found.point, .normal = found.normal, .front = found.front, .distance = found.distance};
    if (!shownNormals.empty()) {
        const math::Vec3 normal = shownNormals[vertices[0]] * weights.x + shownNormals[vertices[1]] * weights.y + shownNormals[vertices[2]] * weights.z;
        hit.smoothNormal = normal.getLengthSquared() > 0.0F ? normal.getNormalized() : normal;
    }

    if (!uv0.empty()) {
        hit.uv = uv0[vertices[0]] * weights.x + uv0[vertices[1]] * weights.y + uv0[vertices[2]] * weights.z;
    }

    return hit;
}

} // namespace haylen::graphics3d
