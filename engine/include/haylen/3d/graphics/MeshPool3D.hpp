#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/graphics/Buffer.hpp"

namespace haylen::graphics {
class Device;
}

namespace haylen::graphics3d {

// Shared handle to a pool of meshes that lie in the same vertex and index buffers, such as the rocks, the plants and the props of a level. A mesh takes its place in the pool with the option `pool` of `Mesh3D`, and is a mesh like any other, with its own bounds, levels of detail, draw range and picking. The renderer draws the meshes of a pool that share a material with the least commands the device allows, down to one for all of them. The buffers grow as the meshes need, and the place of a mesh goes back to the pool after its last handle goes away.
class MeshPool3D final {
  public:
    // The attributes that every mesh of the pool holds, the layout of its vertex buffers, and the vertices and the indices it has room for before its buffers grow. The indices take 32 bits.
    struct Options {
        std::vector<MeshData3D::Semantic> attributes{MeshData3D::Semantic::Position, MeshData3D::Semantic::Normal, MeshData3D::Semantic::Tangent, MeshData3D::Semantic::Uv0};
        Mesh3D::Layout layout = Mesh3D::Layout::Interleaved;
        std::uint32_t vertices = 65536;
        std::uint32_t indices = 262144;
        std::string_view label{};
    };

  private:
    struct State;

  public:
    // The place of a mesh in the pool, which goes back to the pool with it, from any thread.
    class Block final {
      public:
        Block(std::shared_ptr<State> pool, std::uint32_t firstVertex, std::uint32_t vertexCount, std::uint32_t firstIndex, std::uint32_t indexCount) noexcept;
        ~Block();
        Block(const Block&) = delete;
        Block& operator=(const Block&) = delete;

        [[nodiscard]] std::uint32_t getFirstVertex() const noexcept {
            return firstVertex;
        }
        [[nodiscard]] std::uint32_t getFirstIndex() const noexcept {
            return firstIndex;
        }

        // The pool that the block lies in.
        [[nodiscard]] MeshPool3D getPool() const noexcept;

        // The number and the buffers of the pool, which a draw reads without taking a handle to the pool.
        [[nodiscard]] std::uint32_t getPoolId() const noexcept;
        [[nodiscard]] std::span<const graphics::Buffer> getVertexBuffers() const noexcept;
        [[nodiscard]] const graphics::Buffer& getIndexBuffer() const noexcept;

        // The normals of the contours of the meshes of the pool, in the format of `Mesh3D::kContourNormalFormat` at the places of their vertices, which the pool holds from the first mesh that brings some on.
        [[nodiscard]] const graphics::Buffer& getContourNormals() const noexcept;
        void writeContourNormals(graphics::Device& device, std::span<const std::byte> normals) const;

        // The barycentric coordinates of the meshes of the pool, in the format of `Mesh3D::kBarycentricFormat` at the places of their vertices, which the pool holds from the first mesh that brings some on, and which a mesh writes from one of its vertices on.
        [[nodiscard]] const graphics::Buffer& getBarycentrics() const noexcept;
        void writeBarycentrics(graphics::Device& device, std::uint32_t vertex, std::span<const std::byte> values) const;

      private:
        std::shared_ptr<State> state;
        std::uint32_t firstVertex = 0;
        std::uint32_t vertexCount = 0;
        std::uint32_t firstIndex = 0;
        std::uint32_t indexCount = 0;
    };

    MeshPool3D() = default;

    // Throws `std::invalid_argument` for attributes without positions, for one named twice and for the joints and the weights of a skin, whose meshes keep buffers of their own.
    [[nodiscard]] static MeshPool3D create(graphics::Device& device, const Options& options);
    [[nodiscard]] static MeshPool3D create(graphics::Device& device);

    [[nodiscard]] bool isValid() const noexcept {
        return state != nullptr;
    }
    [[nodiscard]] Mesh3D::Layout getLayout() const noexcept;
    [[nodiscard]] bool has(MeshData3D::Semantic semantic) const noexcept;
    [[nodiscard]] std::span<const Mesh3D::Attribute> getAttributes() const noexcept;
    [[nodiscard]] std::span<const int> getStrides() const noexcept;

    // The meshes of the pool, the vertices and the indices they take, and those the buffers have room for.
    [[nodiscard]] std::size_t getMeshCount() const noexcept;
    [[nodiscard]] std::uint32_t getVertexCount() const noexcept;
    [[nodiscard]] std::uint32_t getIndexCount() const noexcept;
    [[nodiscard]] std::uint32_t getVertexCapacity() const noexcept;
    [[nodiscard]] std::uint32_t getIndexCapacity() const noexcept;

    // Takes a place for a mesh, growing the buffers of the pool when no free place holds it, before the passes of the frame. Throws `std::length_error` for a pool that would hold more vertices or indices than indices of 32 bits reach.
    [[nodiscard]] std::shared_ptr<const Block> allocate(graphics::Device& device, std::uint32_t vertices, std::uint32_t indices) const;

    [[nodiscard]] bool operator==(const MeshPool3D& other) const noexcept {
        return state == other.state;
    }

  private:
    explicit MeshPool3D(std::shared_ptr<State> value) noexcept : state(std::move(value)) {}

    std::shared_ptr<State> state;
};

} // namespace haylen::graphics3d
