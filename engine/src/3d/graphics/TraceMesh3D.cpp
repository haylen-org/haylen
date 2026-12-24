#include "3d/graphics/TraceMesh3D.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>

namespace haylen::graphics3d {

TraceMesh3D TraceMesh3D::build(const Source& source) {
    TraceMesh3D mesh{.submeshes = source.submeshes.size()};
    const Mesh3D::Attribute* const position = find(source, MeshData3D::Semantic::Position);
    const Mesh3D::Attribute* const normal = find(source, MeshData3D::Semantic::Normal);
    const Mesh3D::Attribute* const tangent = find(source, MeshData3D::Semantic::Tangent);
    const Mesh3D::Attribute* const first = find(source, MeshData3D::Semantic::Uv0);
    const Mesh3D::Attribute* const second = find(source, MeshData3D::Semantic::Uv1);
    const Mesh3D::Attribute* const color = find(source, MeshData3D::Semantic::Color);

    std::vector<math::Vec3> positions(source.vertexCount);
    mesh.points.resize(source.vertexCount);
    mesh.details.resize(source.vertexCount * kDetailVectors);
    for (std::size_t vertex = 0; vertex < source.vertexCount; ++vertex) {
        const std::array<float, 3> place = read<3>(source, position, vertex, {});
        const std::array<float, 3> facing = read<3>(source, normal, vertex, {});
        const std::array<float, 4> along = read<4>(source, tangent, vertex, {0.0F, 0.0F, 0.0F, 1.0F});
        const std::array<float, 2> uv0 = read<2>(source, first, vertex, {});
        const std::array<float, 2> uv1 = read<2>(source, second, vertex, uv0);
        const std::array<float, 4> tint = read<4>(source, color, vertex, {1.0F, 1.0F, 1.0F, 1.0F});

        std::uint32_t channels = 0;
        for (std::size_t channel = 0; channel < tint.size(); ++channel) {
            channels |= static_cast<std::uint32_t>(std::lround(std::clamp(tint[channel], 0.0F, 1.0F) * 255.0F)) << (channel * 8);
        }

        positions[vertex] = {place[0], place[1], place[2]};
        mesh.points[vertex] = {std::bit_cast<std::uint32_t>(place[0]), std::bit_cast<std::uint32_t>(place[1]), std::bit_cast<std::uint32_t>(place[2]), packDirection({facing[0], facing[1], facing[2]})};
        mesh.details[vertex * kDetailVectors] = {std::bit_cast<std::uint32_t>(uv0[0]), std::bit_cast<std::uint32_t>(uv0[1]), std::bit_cast<std::uint32_t>(uv1[0]), std::bit_cast<std::uint32_t>(uv1[1])};
        mesh.details[vertex * kDetailVectors + 1] = {packDirection({along[0], along[1], along[2]}), std::bit_cast<std::uint32_t>(along[3]), channels, 0};
    }

    const std::vector<std::uint32_t> indices = readIndices(source);
    std::vector<Words> corners;
    std::vector<math::Box3D> boxes;
    for (std::size_t submesh = 0; submesh < source.submeshes.size(); ++submesh) {
        const std::size_t begin = std::min<std::size_t>(source.submeshes[submesh].firstIndex, indices.size());
        const std::size_t end = std::min<std::size_t>(begin + source.submeshes[submesh].indexCount, indices.size());
        for (std::size_t corner = begin; corner + 3 <= end; corner += 3) {
            const Words triangle{indices[corner] - source.firstVertex, indices[corner + 1] - source.firstVertex, indices[corner + 2] - source.firstVertex, static_cast<std::uint32_t>(submesh)};
            if (std::max({triangle[0], triangle[1], triangle[2]}) >= source.vertexCount) {
                continue;
            }

            const std::array<math::Vec3, 3> places{positions[triangle[0]], positions[triangle[1]], positions[triangle[2]]};
            const bool finite = std::ranges::all_of(places, [](math::Vec3 place) { return std::isfinite(place.x) && std::isfinite(place.y) && std::isfinite(place.z); });
            if (finite) {
                corners.push_back(triangle);
                boxes.push_back(math::Box3D::bounds(places));
            }
        }
    }

    spatial3d::BvhNodes3D tree;
    std::vector<std::uint32_t> order;
    tree.build(boxes, order);
    mesh.box = tree.getBounds().value_or(math::Box3D{});
    mesh.depth = tree.getDepth();
    writeNodes(tree, 0, mesh.nodes);
    mesh.triangles.reserve(order.size());
    for (const std::uint32_t triangle : order) {
        mesh.triangles.push_back(corners[triangle]);
    }

    return mesh;
}

void TraceMesh3D::writeNodes(const spatial3d::BvhNodes3D& tree, std::uint32_t firstLeaf, std::vector<Words>& nodes) {
    const auto start = static_cast<std::uint32_t>(nodes.size() / kNodeVectors);
    for (const spatial3d::BvhNodes3D::Node& node : tree.getNodes()) {
        const std::uint32_t link = node.isLeaf() ? firstLeaf + node.first : start + node.second;
        const std::uint32_t count = node.isLeaf() ? node.count : 0;
        nodes.push_back({std::bit_cast<std::uint32_t>(node.box.min.x), std::bit_cast<std::uint32_t>(node.box.min.y), std::bit_cast<std::uint32_t>(node.box.min.z), link});
        nodes.push_back({std::bit_cast<std::uint32_t>(node.box.max.x), std::bit_cast<std::uint32_t>(node.box.max.y), std::bit_cast<std::uint32_t>(node.box.max.z), count});
    }
}

std::uint32_t TraceMesh3D::packDirection(math::Vec3 direction) noexcept {
    constexpr float kLargest = 32767.0F;
    constexpr std::uint32_t kNone = 0x80008000U;
    const float sum = std::abs(direction.x) + std::abs(direction.y) + std::abs(direction.z);
    if (!(sum > 0.0F) || !std::isfinite(sum)) {
        return kNone;
    }

    float across = direction.x / sum;
    float down = direction.y / sum;
    if (direction.z < 0.0F) {
        const float folded = (1.0F - std::abs(down)) * (across < 0.0F ? -1.0F : 1.0F);
        down = (1.0F - std::abs(across)) * (down < 0.0F ? -1.0F : 1.0F);
        across = folded;
    }

    const auto low = static_cast<std::uint16_t>(std::lround(across * kLargest));
    const auto high = static_cast<std::uint16_t>(std::lround(down * kLargest));
    return static_cast<std::uint32_t>(low) | static_cast<std::uint32_t>(high) << 16U;
}

std::vector<std::uint32_t> TraceMesh3D::readIndices(const Source& source) {
    if (source.indexType == gpu::Device::IndexType::Uint32) {
        std::vector<std::uint32_t> indices(source.indices.size() / sizeof(std::uint32_t));
        std::memcpy(indices.data(), source.indices.data(), indices.size() * sizeof(std::uint32_t));
        return indices;
    }

    std::vector<std::uint16_t> narrow(source.indices.size() / sizeof(std::uint16_t));
    std::memcpy(narrow.data(), source.indices.data(), narrow.size() * sizeof(std::uint16_t));
    return {narrow.begin(), narrow.end()};
}

const Mesh3D::Attribute* TraceMesh3D::find(const Source& source, MeshData3D::Semantic semantic) noexcept {
    const auto found = std::ranges::find(source.attributes, semantic, &Mesh3D::Attribute::semantic);
    return found == source.attributes.end() ? nullptr : &*found;
}

template <std::size_t Count> std::array<float, Count> TraceMesh3D::read(const Source& source, const Mesh3D::Attribute* attribute, std::size_t vertex, const std::array<float, Count>& missing) noexcept {
    if (attribute == nullptr) {
        return missing;
    }

    const auto buffer = static_cast<std::size_t>(attribute->buffer);
    const std::vector<std::byte>& bytes = source.vertices[buffer];
    const std::size_t place = vertex * static_cast<std::size_t>(source.strides[buffer]) + static_cast<std::size_t>(attribute->offset);
    std::array<float, Count> values = missing;
    if (place + sizeof(values) <= bytes.size()) {
        std::memcpy(values.data(), bytes.data() + place, sizeof(values));
    }

    return values;
}

} // namespace haylen::graphics3d
