#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <unordered_map>
#include <vector>

#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Buffer.hpp"

namespace haylen::graphics {
class Device;
} // namespace haylen::graphics

namespace haylen::graphics3d {

// The edges of the triangles of the meshes that a wireframe view draws, two indices for each edge, which it makes from the indices that a mesh holds on the GPU. It reads those of a mesh that never changes back once, which takes a few frames, and takes those of a dynamic mesh from the bytes that its updates change.
class MeshEdges3D final {
  public:
    explicit MeshEdges3D(graphics::Device& graphics) noexcept;

    // The indices of the edges of a mesh, or none with whether they are still read back.
    struct Edges {
        const graphics::Buffer* indices = nullptr;
        bool waits = false;
    };

    // The edges of the mesh in the size of its own indices, where the edges of the triangles from the index `n` past the first one of the mesh start at `2 * n`.
    [[nodiscard]] Edges find(const Mesh3D& mesh, std::uint64_t frame);

    // Lets go of the edges of the meshes that no wireframe drew for a while.
    void collect(std::uint64_t frame);

    // Lets go of every edge, which another GPU device than the one that made it lacks.
    void clear() noexcept;

  private:
    static constexpr std::uint64_t kKeptFrames = 300;

    // The indices that the edges came from: the buffer on the GPU, the range of the mesh in it and, for a dynamic mesh, the version of its content.
    struct Source {
        std::uint64_t buffer = 0;
        std::size_t offset = 0;
        std::size_t size = 0;
        std::uint32_t version = 0;

        [[nodiscard]] bool operator==(const Source&) const noexcept = default;
    };

    struct Entry {
        Source source;
        graphics::Buffer edges;
        std::uint64_t frame = 0;
        bool waits = false;
    };

    [[nodiscard]] static Source getSource(const Mesh3D& mesh) noexcept;
    void read(const Mesh3D& mesh, const Source& source);
    void write(Entry& entry, gpu::Device::IndexType type, std::span<const std::byte> indices);

    // Writes the two ends of the three edges of each triangle.
    template <typename Index> static void packEdges(std::span<const std::byte> indices, std::vector<std::byte>& edges);

    graphics::Device& device;
    std::unordered_map<std::uint32_t, Entry> entries;
    std::vector<std::byte> packed;
    core::LifetimeSource reading;
};

} // namespace haylen::graphics3d
