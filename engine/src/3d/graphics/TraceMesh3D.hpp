#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/spatial/BvhNodes3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// A mesh as the rays of `haylen/3d/trace3d.glsl` read it: a tree of boxes over the triangles of its first level, the triangles in the order of its leaves, and the vertices with what a surface reads of them. Its links and its vertices count from its own start.
struct TraceMesh3D {
    // Four words of a storage buffer, where a number with a fraction keeps the bits of its float.
    using Words = std::array<std::uint32_t, 4>;

    // What the buffers of a mesh hold on the GPU: the bytes of each vertex buffer with the bytes from one vertex to the next, the place of each attribute in them, and the indices with the submeshes of the first level and the number that they give the first vertex.
    struct Source {
        std::vector<std::vector<std::byte>> vertices;
        std::vector<int> strides;
        std::vector<Mesh3D::Attribute> attributes;
        std::vector<std::byte> indices{};
        gpu::Device::IndexType indexType = gpu::Device::IndexType::Uint16;
        std::vector<MeshData3D::Submesh> submeshes;
        std::uint32_t vertexCount = 0;
        std::uint32_t firstVertex = 0;
    };

    // The vectors that a node takes, and those that a vertex takes in `details`.
    static constexpr std::size_t kNodeVectors = 2;
    static constexpr std::size_t kDetailVectors = 2;

    std::vector<Words> nodes{};
    std::vector<Words> triangles{};
    std::vector<Words> points{};

    // The first and the second texture coordinates of each vertex, and then its tangent with the side of the bitangent and its color as 8 bits for each channel.
    std::vector<Words> details{};
    math::Box3D box{};
    int depth = 0;
    std::size_t submeshes = 0;

    // Builds the tree, which takes a while for a large mesh and touches nothing but its source, so a worker builds it. A triangle whose corners are not all finite, or name no vertex, takes no part.
    [[nodiscard]] static TraceMesh3D build(const Source& source);

    // Writes the nodes of a tree after those that the list holds, with the links to children counted from the start of the list and those of the leaves from `firstLeaf` on.
    static void writeNodes(const spatial3d::BvhNodes3D& tree, std::uint32_t firstLeaf, std::vector<Words>& nodes);

    // A direction as two signed values of 16 bits of the octahedral encoding, or the lowest value twice for one without a length.
    [[nodiscard]] static std::uint32_t packDirection(math::Vec3 direction) noexcept;

  private:
    [[nodiscard]] static std::vector<std::uint32_t> readIndices(const Source& source);
    [[nodiscard]] static const Mesh3D::Attribute* find(const Source& source, MeshData3D::Semantic semantic) noexcept;

    // The numbers of an attribute of a vertex, or those given for a mesh without the attribute.
    template <std::size_t Count> [[nodiscard]] static std::array<float, Count> read(const Source& source, const Mesh3D::Attribute* attribute, std::size_t vertex, const std::array<float, Count>& missing) noexcept;
};

} // namespace haylen::graphics3d
