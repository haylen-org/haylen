#include "3d/graphics/MeshDeformation3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <format>
#include <limits>
#include <stdexcept>
#include <utility>

#include "haylen/math/Box3D.hpp"
#include "haylen/math/Mat3.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

MeshDeformation3D::Packed MeshDeformation3D::pack(const animation3d::SkinWeights3D* skin, const animation3d::MorphTargets3D* morphs, std::span<const math::Vec3> positions, bool restPositions) {
    Packed packed;
    packed.texels.resize(static_cast<std::size_t>(Mesh3D::kDeformationHeader) * 4, 0.0F);
    if (skin != nullptr) {
        packSkin(*skin, packed);
        boundJoints(*skin, positions, packed);
    }

    if (morphs != nullptr && morphs->getTargetCount() > 0) {
        packMorphs(*morphs, packed.texels.size() / 4, packed);
    }

    if (restPositions) {
        packPositions(positions, packed);
    }

    // The header tells the vertex stages and the compute programs the influences of each vertex, where the ranges and the entries of the targets start, which attributes an entry moves, 1 for normals plus 2 for tangents, and where the positions start.
    const Mesh3D::Deformation& deformation = packed.deformation;
    packed.texels[0] = static_cast<float>(deformation.influenceCount);
    packed.texels[1] = static_cast<float>(deformation.rangesTexel);
    packed.texels[2] = static_cast<float>(deformation.entriesTexel);
    packed.texels[3] = static_cast<float>((deformation.morphsNormals ? 1 : 0) + (deformation.morphsTangents ? 2 : 0));
    packed.texels[4] = static_cast<float>(deformation.positionsTexel);

    // The image keeps whole rows, so the last row fills with zeros.
    const auto width = static_cast<std::size_t>(Mesh3D::kDeformationWidth);
    const std::size_t rows = std::max<std::size_t>(1, (packed.texels.size() / 4 + width - 1) / width);
    packed.texels.resize(rows * width * 4, 0.0F);
    packed.rows = static_cast<int>(rows);
    return packed;
}

animation3d::SkinWeights3D MeshDeformation3D::readSkin(const MeshData3D& data) {
    const std::size_t count = data.getVertexCount();
    std::vector<std::uint16_t> joints(count * 4);
    std::vector<float> weights(count * 4);
    std::size_t jointCount = 0;
    for (std::size_t vertex = 0; vertex < count; ++vertex) {
        const math::Vec4 weight = data.weights[vertex];
        const float sum = weight.x + weight.y + weight.z + weight.w;
        if (!(sum > 0.0F)) {
            throw std::invalid_argument(std::format("The weights of vertex {} of the mesh add up to 0, so its joints move it nowhere. Give every vertex of a mesh with joints weights that add up to more than 0.", vertex + 1));
        }

        const std::array<float, 4> shares{weight.x / sum, weight.y / sum, weight.z / sum, weight.w / sum};
        for (std::size_t place = 0; place < 4; ++place) {
            joints[vertex * 4 + place] = data.joints[vertex][place];
            weights[vertex * 4 + place] = shares[place];
            jointCount = std::max<std::size_t>(jointCount, data.joints[vertex][place] + 1U);
        }
    }

    return {4, std::move(joints), std::move(weights), jointCount};
}

// A target keeps the vertices whose differences are not all zero, with the differences of the attributes it moves.
animation3d::MorphTargets3D MeshDeformation3D::readMorphs(const MeshData3D& data) {
    const std::size_t count = data.getVertexCount();
    std::vector<animation3d::MorphTargets3D::Target> targets;
    targets.reserve(data.morphTargets.size());
    for (const MeshData3D::MorphTarget& morph : data.morphTargets) {
        animation3d::MorphTargets3D::Target& target = targets.emplace_back();
        target.name = morph.name;
        for (std::size_t vertex = 0; vertex < count; ++vertex) {
            const math::Vec3 position = morph.positions.empty() ? math::Vec3{} : morph.positions[vertex];
            const math::Vec3 normal = morph.normals.empty() ? math::Vec3{} : morph.normals[vertex];
            const math::Vec3 tangent = morph.tangents.empty() ? math::Vec3{} : morph.tangents[vertex];
            if (position.isZero() && normal.isZero() && tangent.isZero()) {
                continue;
            }

            target.vertices.push_back(static_cast<std::uint32_t>(vertex));
            if (!morph.positions.empty()) {
                target.positions.push_back(position);
            }

            if (!morph.normals.empty()) {
                target.normals.push_back(normal);
            }

            if (!morph.tangents.empty()) {
                target.tangents.push_back(tangent);
            }
        }
    }

    return animation3d::MorphTargets3D::withSharedNames(count, std::move(targets));
}

// Each vertex takes its joints as floats, four to a texel, and then its weights, four to a texel, after the header.
void MeshDeformation3D::packSkin(const animation3d::SkinWeights3D& skin, Packed& packed) {
    const std::size_t influences = skin.getInfluenceCount();
    const std::span<const std::uint16_t> joints = skin.getJoints();
    const std::span<const float> weights = skin.getWeights();
    const std::size_t first = packed.texels.size();
    packed.texels.resize(first + skin.getVertexCount() * influences * 2, 0.0F);
    for (std::size_t vertex = 0; vertex < skin.getVertexCount(); ++vertex) {
        float* target = packed.texels.data() + first + vertex * influences * 2;
        for (std::size_t place = 0; place < influences; ++place) {
            target[place] = static_cast<float>(joints[vertex * influences + place]);
            target[influences + place] = weights[vertex * influences + place];
        }
    }

    packed.deformation.jointCount = static_cast<std::uint32_t>(skin.getJointCount());
    packed.deformation.influenceCount = static_cast<std::uint32_t>(influences);
}

// The entries of the targets turn from the vertices of each target into the targets of each vertex: a range of each vertex, its first entry and their count, and then the entries of every vertex in order, each the difference of the position with the target, then those of the normal and the tangent where any target moves them.
void MeshDeformation3D::packMorphs(const animation3d::MorphTargets3D& morphs, std::size_t first, Packed& packed) {
    const std::span<const animation3d::MorphTargets3D::Target> targets = morphs.getTargets();
    const bool normals = std::ranges::any_of(targets, [](const animation3d::MorphTargets3D::Target& target) { return !target.normals.empty(); });
    const bool tangents = std::ranges::any_of(targets, [](const animation3d::MorphTargets3D::Target& target) { return !target.tangents.empty(); });
    const std::size_t entryTexels = 1U + (normals ? 1U : 0U) + (tangents ? 1U : 0U);
    const std::size_t vertexCount = morphs.getVertexCount();

    std::vector<std::uint32_t> starts(vertexCount + 1, 0);
    for (const animation3d::MorphTargets3D::Target& target : targets) {
        for (const std::uint32_t vertex : target.vertices) {
            ++starts[vertex + 1];
        }
    }

    for (std::size_t vertex = 0; vertex < vertexCount; ++vertex) {
        starts[vertex + 1] += starts[vertex];
    }

    const std::size_t ranges = first;
    const std::size_t entries = ranges + vertexCount;
    packed.texels.resize((entries + starts[vertexCount] * entryTexels) * 4, 0.0F);
    for (std::size_t vertex = 0; vertex < vertexCount; ++vertex) {
        float* range = packed.texels.data() + (ranges + vertex) * 4;
        range[0] = static_cast<float>(starts[vertex]);
        range[1] = static_cast<float>(starts[vertex + 1] - starts[vertex]);
    }

    std::vector<std::uint32_t> cursors(starts.begin(), starts.end() - 1);
    packed.morphReaches.assign(targets.size(), 0.0F);
    for (std::size_t index = 0; index < targets.size(); ++index) {
        const animation3d::MorphTargets3D::Target& target = targets[index];
        for (std::size_t item = 0; item < target.vertices.size(); ++item) {
            const std::uint32_t entry = cursors[target.vertices[item]]++;
            float* values = packed.texels.data() + (entries + entry * entryTexels) * 4;
            const math::Vec3 position = target.positions.empty() ? math::Vec3{} : target.positions[item];
            values[0] = position.x;
            values[1] = position.y;
            values[2] = position.z;
            values[3] = static_cast<float>(index);
            packed.morphReaches[index] = std::max(packed.morphReaches[index], position.getLength());

            float* next = values + 4;
            if (normals) {
                const math::Vec3 normal = target.normals.empty() ? math::Vec3{} : target.normals[item];
                next[0] = normal.x;
                next[1] = normal.y;
                next[2] = normal.z;
                next += 4;
            }

            if (tangents) {
                const math::Vec3 tangent = target.tangents.empty() ? math::Vec3{} : target.tangents[item];
                next[0] = tangent.x;
                next[1] = tangent.y;
                next[2] = tangent.z;
            }
        }
    }

    Mesh3D::Deformation& deformation = packed.deformation;
    deformation.morphTargetCount = static_cast<std::uint32_t>(targets.size());
    deformation.rangesTexel = static_cast<int>(ranges);
    deformation.entriesTexel = static_cast<int>(entries);
    deformation.entryTexels = static_cast<int>(entryTexels);
    deformation.morphsNormals = normals;
    deformation.morphsTangents = tangents;
}

// Each vertex takes its position as a texel after the skin and the targets, with 0 in its fourth number.
void MeshDeformation3D::packPositions(std::span<const math::Vec3> positions, Packed& packed) {
    const std::size_t first = packed.texels.size() / 4;
    packed.texels.resize((first + positions.size()) * 4, 0.0F);
    for (std::size_t vertex = 0; vertex < positions.size(); ++vertex) {
        float* texel = packed.texels.data() + (first + vertex) * 4;
        texel[0] = positions[vertex].x;
        texel[1] = positions[vertex].y;
        texel[2] = positions[vertex].z;
    }

    packed.deformation.positionsTexel = static_cast<int>(first);
}

// The sphere of a joint holds the positions of every vertex that it moves with a weight above 0, around the middle of their box.
void MeshDeformation3D::boundJoints(const animation3d::SkinWeights3D& skin, std::span<const math::Vec3> positions, Packed& packed) {
    const std::size_t influences = skin.getInfluenceCount();
    const std::span<const std::uint16_t> joints = skin.getJoints();
    const std::span<const float> weights = skin.getWeights();
    constexpr float kFar = std::numeric_limits<float>::max();
    std::vector<math::Box3D> boxes(skin.getJointCount(), math::Box3D{{kFar, kFar, kFar}, {-kFar, -kFar, -kFar}});
    for (std::size_t vertex = 0; vertex < skin.getVertexCount(); ++vertex) {
        for (std::size_t place = 0; place < influences; ++place) {
            if (weights[vertex * influences + place] <= 0.0F) {
                continue;
            }

            math::Box3D& box = boxes[joints[vertex * influences + place]];
            box.min = math::Vec3::min(box.min, positions[vertex]);
            box.max = math::Vec3::max(box.max, positions[vertex]);
        }
    }

    std::vector<float> reaches(boxes.size(), -1.0F);
    for (std::size_t vertex = 0; vertex < skin.getVertexCount(); ++vertex) {
        for (std::size_t place = 0; place < influences; ++place) {
            if (weights[vertex * influences + place] <= 0.0F) {
                continue;
            }

            const std::uint16_t joint = joints[vertex * influences + place];
            const math::Vec3 center = (boxes[joint].min + boxes[joint].max) * 0.5F;
            reaches[joint] = std::max(reaches[joint], math::Vec3::distanceSquared(center, positions[vertex]));
        }
    }

    for (std::size_t joint = 0; joint < boxes.size(); ++joint) {
        if (reaches[joint] < 0.0F) {
            continue;
        }

        const math::Vec3 center = (boxes[joint].min + boxes[joint].max) * 0.5F;
        packed.jointBounds.push_back({.joint = static_cast<std::uint32_t>(joint), .sphere = {.center = center, .radius = std::sqrt(reaches[joint])}});
    }
}

math::DualQuat MeshDeformation3D::readTurn(std::span<const float, animation3d::Skin3D::kRowFloats> rows) noexcept {
    const math::Vec3 x{rows[0], rows[4], rows[8]};
    const math::Vec3 y{rows[1], rows[5], rows[9]};
    const math::Vec3 z{rows[2], rows[6], rows[10]};
    const math::Mat3 axes = math::Mat3::fromColumns(x * (1.0F / x.getLength()), y * (1.0F / y.getLength()), z * (1.0F / z.getLength()));
    const math::Quat turn = axes.getDeterminant() < 0.0F ? math::Mat4::fromLinear(axes, {}).decompose().rotation : math::Quat::fromMatrix(axes);
    return math::DualQuat::fromRotationTranslation(turn, {rows[3], rows[7], rows[11]});
}

} // namespace haylen::graphics3d
