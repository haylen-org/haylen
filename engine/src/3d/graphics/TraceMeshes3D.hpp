#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <unordered_map>
#include <vector>

#include "3d/graphics/TraceMesh3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/core/LifetimeSource.hpp"

namespace haylen::core {
class JobSystem;
} // namespace haylen::core

namespace haylen::graphics {
class Buffer;
class Device;
} // namespace haylen::graphics

namespace haylen::graphics3d {

// The meshes that rays walk through, each made once from the vertices and the indices that the mesh holds on the GPU, which come back in a few frames, on a worker. A mesh whose content changes is made again.
class TraceMeshes3D final {
  public:
    TraceMeshes3D(graphics::Device& graphics, core::JobSystem& workers) noexcept;

    // The mesh as rays read it with a number that no other content of any mesh takes, or none with whether it is still made. A mesh that neither waits nor is there failed to come back from the GPU, which the log says. A mesh that waits holds the last content that was made of it, if any, which rays that follow a moving world read meanwhile.
    struct Found {
        std::shared_ptr<const TraceMesh3D> mesh{};
        std::uint64_t revision = 0;
        bool waits = false;
    };

    [[nodiscard]] Found find(const Mesh3D& mesh, std::uint64_t frame);

    // Whether the content of the number is what the mesh holds now, without asking for another one.
    [[nodiscard]] bool isCurrent(const Mesh3D& mesh, std::uint64_t revision) const noexcept;

    // Lets go of the meshes that no ray asked for in a while.
    void collect(std::uint64_t frame);

    // Lets go of every mesh, whose buffers went with their GPU device.
    void clear() noexcept;

  private:
    static constexpr std::uint64_t kKeptFrames = 300;

    // The content that a mesh was made from: its buffers on the GPU, its place in those of a pool, and the version of its vertices, indices and draw range.
    struct Key {
        std::uint64_t vertices = 0;
        std::uint64_t indices = 0;
        std::uint32_t firstVertex = 0;
        std::uint32_t firstIndex = 0;
        std::uint32_t version = 0;

        [[nodiscard]] bool operator==(const Key&) const noexcept = default;
    };

    // The content of the mesh that its last tree was asked for, with the last tree that was made, and whether one is on its way. A mesh that changes meanwhile waits for it, so one that changes in every frame still gets a tree after the other.
    struct Entry {
        std::optional<Key> key{};
        Found found{};
        bool making = false;
        std::uint64_t frame = 0;
    };

    // The buffers of a mesh on their way back from the GPU, with the count of those that are missing and why one failed.
    struct Reading {
        Key key{};
        TraceMesh3D::Source source{};
        std::size_t missing = 0;
        std::optional<core::Failure> failure{};
    };

    [[nodiscard]] static Key getKey(const Mesh3D& mesh) noexcept;
    [[nodiscard]] static TraceMesh3D::Source describe(const Mesh3D& mesh);
    void read(const Mesh3D& mesh, const Key& key);
    void readPart(std::uint32_t id, const std::shared_ptr<Reading>& reading, const graphics::Buffer& buffer, std::size_t offset, std::vector<std::byte>& target);
    void build(std::uint32_t id, const Key& key, TraceMesh3D::Source source);
    void fail(std::uint32_t id, const Key& key, const core::Failure& failure);

    // The entry of the mesh that still waits for the content, or null once the mesh left.
    [[nodiscard]] Entry* findWaiting(std::uint32_t id, const Key& key) noexcept;

    graphics::Device& device;
    core::JobSystem& jobs;
    std::unordered_map<std::uint32_t, Entry> entries;
    std::uint64_t revisions = 0;
    core::LifetimeSource owner;
};

} // namespace haylen::graphics3d
