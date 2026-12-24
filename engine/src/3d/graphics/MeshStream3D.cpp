#include "3d/graphics/MeshStream3D.hpp"

#include <algorithm>
#include <ranges>
#include <utility>

#include "3d/gltf/AccessorView3D.hpp"
#include "3d/gltf/MeshSource3D.hpp"
#include "3d/graphics/VertexLayout3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

MeshStream3D::MeshStream3D(const gltf::GltfDocument3D& document, Options value) : file(document.file), options(std::move(value)) {
    measureBounds(document);

    std::vector<Counts> levels;
    Counts whole;
    for (std::size_t level = 0; level < options.meshes.size(); ++level) {
        levels.push_back(count(document, level));
        whole.vertices += levels.back().vertices;
        whole.indices += levels.back().indices;
    }

    if (whole.vertices > Mesh3D::kNarrowVertices) {
        indexType = gpu::Device::IndexType::Uint32;
    }

    // Each start holds the levels below it, in one mesh of its own next to the lowest level, which stays.
    const std::size_t vertexBytes = getVertexBytes(document) + getDeformationBytes(document);
    const std::size_t indexBytes = indexType == gpu::Device::IndexType::Uint16 ? sizeof(std::uint16_t) : sizeof(std::uint32_t);
    const std::size_t lowest = levels.back().vertices * vertexBytes + levels.back().indices * indexBytes;
    std::size_t bytes = 0;
    for (std::size_t level = levels.size(); level-- > 0;) {
        bytes += levels[level].vertices * vertexBytes + levels[level].indices * indexBytes;
        starts.push_back({.level = static_cast<int>(level), .bytes = level + 1 == levels.size() ? lowest : lowest + bytes});
    }

    std::ranges::reverse(starts);
}

// A mesh draws no more vertices than its triangles have corners, and gives each corner a vertex of its own where it makes flat normals or barycentric coordinates.
MeshStream3D::Counts MeshStream3D::count(const gltf::GltfDocument3D& document, std::size_t level) const {
    Counts counts;
    for (const GltfMeshReader3D::Part& part : options.levels.parts[level]) {
        const gltf::GltfMesh3D::Primitive& primitive = document.meshes[part.mesh].primitives[part.primitive];
        const std::size_t corners = countCorners(document, primitive);
        const auto vertices = static_cast<std::size_t>(document.accessors[primitive.attributes.front().accessor].count);
        const bool split = options.barycentrics || !primitive.findAttribute("NORMAL");
        counts.vertices += split ? corners : std::min(corners, vertices);
        counts.indices += corners;
    }

    return counts;
}

std::size_t MeshStream3D::countCorners(const gltf::GltfDocument3D& document, const gltf::GltfMesh3D::Primitive& primitive) {
    const auto corners = static_cast<std::size_t>(document.accessors[primitive.indices.value_or(primitive.attributes.front().accessor)].count);
    if (primitive.mode == gltf::GltfMesh3D::Primitive::Mode::Triangles) {
        return corners / 3 * 3;
    }

    return corners < 3 ? 0 : (corners - 2) * 3;
}

// Every part of every level holds the same attributes, so the first one tells them.
std::size_t MeshStream3D::getVertexBytes(const gltf::GltfDocument3D& document) const {
    using Semantic = MeshData3D::Semantic;
    const GltfMeshReader3D::Part& part = options.levels.parts.front().front();
    const gltf::GltfMesh3D::Primitive& primitive = document.meshes[part.mesh].primitives[part.primitive];
    const bool tangents = primitive.findAttribute("NORMAL") && primitive.findAttribute("TANGENT");
    std::size_t bytes = VertexLayout3D::getGpuSize(Semantic::Position) + VertexLayout3D::getGpuSize(Semantic::Normal);
    bytes += tangents ? VertexLayout3D::getGpuSize(Semantic::Tangent) : 0;
    bytes += options.levels.uv0 ? VertexLayout3D::getGpuSize(Semantic::Uv0) : 0;
    bytes += options.levels.uv1 ? VertexLayout3D::getGpuSize(Semantic::Uv1) : 0;
    bytes += primitive.findAttribute("COLOR_0") ? VertexLayout3D::getGpuSize(Semantic::Color) : 0;
    bytes += options.contours ? static_cast<std::size_t>(Mesh3D::kContourNormalStride) : 0;
    bytes += options.barycentrics ? static_cast<std::size_t>(Mesh3D::kBarycentricStride) : 0;
    return bytes;
}

// The deformation image holds the joints and the weights of a vertex four to a texel, a range of its morph entries with an entry of up to three texels for each target, and its position.
std::size_t MeshStream3D::getDeformationBytes(const gltf::GltfDocument3D& document) const {
    constexpr std::size_t kTexelBytes = 4 * sizeof(float);
    const std::size_t targets = document.meshes[options.meshes.front()].getTargetCount();
    if (options.levels.jointCount == 0 && targets == 0) {
        return 0;
    }

    std::size_t texels = options.preskins ? 1 : 0;
    if (options.levels.jointCount > 0) {
        texels += options.levels.wideSkin ? 4 : 2;
    }

    if (targets > 0) {
        // clang-format off
        const auto moves = [&document, this](std::string_view attribute) {
            const std::vector<gltf::GltfMesh3D::Primitive>& primitives = document.meshes[options.meshes.front()].primitives;
            return std::ranges::any_of(primitives.front().targets, [attribute](const std::vector<gltf::GltfMesh3D::Attribute>& target) { return gltf::GltfMesh3D::Attribute::find(target, attribute).has_value(); });
        };
        // clang-format on
        texels += 1 + targets * (1U + (moves("NORMAL") ? 1U : 0U) + (moves("TANGENT") ? 1U : 0U));
    }

    return texels * kTexelBytes;
}

void MeshStream3D::measureBounds(const gltf::GltfDocument3D& document) {
    const GltfMeshReader3D::Part& first = options.levels.parts.front().front();
    const gltf::GltfMesh3D::Primitive& finest = document.meshes[first.mesh].primitives[first.primitive];
    box = readBox(document.accessors[*finest.findAttribute("POSITION")]);
    morphReaches.resize(document.meshes[first.mesh].getTargetCount(), 0.0F);
    for (const GltfMeshReader3D::Part& part : options.levels.parts | std::views::join) {
        const gltf::GltfMesh3D::Primitive& primitive = document.meshes[part.mesh].primitives[part.primitive];
        box = box.merged(readBox(document.accessors[*primitive.findAttribute("POSITION")]));
        for (std::size_t target = 0; target < primitive.targets.size(); ++target) {
            const std::optional<std::size_t> moved = gltf::GltfMesh3D::Attribute::find(primitive.targets[target], "POSITION");
            if (moved) {
                const math::Box3D offsets = readBox(document.accessors[*moved]);
                morphReaches[target] = std::max(morphReaches[target], math::Vec3::max(-offsets.min, offsets.max).getLength());
            }
        }
    }
}

math::Box3D MeshStream3D::readBox(const gltf::GltfAccessor3D& accessor) {
    // clang-format off
    const auto read = [&accessor](const std::vector<double>& stored) {
        const auto number = [&accessor, &stored](std::size_t axis) {
            return static_cast<float>(accessor.normalized ? gltf::AccessorView3D::normalize(accessor.componentType, stored[axis]) : stored[axis]);
        };
        return math::Vec3{number(0), number(1), number(2)};
    };
    // clang-format on
    return {.min = read(accessor.min), .max = read(accessor.max)};
}

gltf::GltfDocument3D MeshStream3D::read(std::size_t level) const {
    return options.source->read(std::span(options.meshes).subspan(level));
}

ModelData3D::Mesh MeshStream3D::decode(gltf::GltfDocument3D& document, std::size_t level) const {
    options.source->finish(document);
    ModelData3D::Mesh mesh;
    GltfMeshReader3D::readLevels(document, options.levels, level, mesh);
    ModelData3D::makeContourNormals(mesh, options.contours);
    if (options.barycentrics) {
        ModelData3D::addBarycentrics(mesh, *options.barycentrics);
    }

    return mesh;
}

bool MeshStream3D::isWaiting(std::uint64_t offset) const noexcept {
    return options.source->isWaiting(offset);
}

} // namespace haylen::graphics3d
