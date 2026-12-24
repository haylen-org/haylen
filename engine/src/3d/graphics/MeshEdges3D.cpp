#include "3d/graphics/MeshEdges3D.hpp"

#include <array>
#include <cstring>
#include <utility>

#include "haylen/core/Log.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/graphics/Device.hpp"

namespace haylen::graphics3d {

MeshEdges3D::MeshEdges3D(graphics::Device& graphics) noexcept : device(graphics) {}

MeshEdges3D::Edges MeshEdges3D::find(const Mesh3D& mesh, std::uint64_t frame) {
    Entry& entry = entries[mesh.getId()];
    entry.frame = frame;
    const Source source = getSource(mesh);
    if (entry.source != source) {
        entry.source = source;
        if (mesh.isDynamic()) {
            write(entry, mesh.getIndexType(), mesh.getIndexBytes());
        } else {
            entry.edges = {};
            entry.waits = true;
            read(mesh, source);
        }
    }

    return {.indices = entry.edges.isValid() ? &entry.edges : nullptr, .waits = entry.waits};
}

void MeshEdges3D::collect(std::uint64_t frame) {
    if (!entries.empty()) {
        std::erase_if(entries, [frame](const auto& entry) { return entry.second.frame + kKeptFrames < frame; });
    }
}

void MeshEdges3D::clear() noexcept {
    entries.clear();
}

// A mesh of a pool holds a range of the indices of the pool, and any other mesh the whole of its own buffer, whose bytes fill its last word.
MeshEdges3D::Source MeshEdges3D::getSource(const Mesh3D& mesh) noexcept {
    const graphics::Buffer& indices = mesh.getIndexBuffer();
    Source source{.buffer = indices.getGpuBuffer().id, .size = indices.getSize()};
    if (mesh.getPoolId() != 0) {
        source.offset = std::size_t{mesh.getFirstIndex()} * sizeof(std::uint32_t);
        source.size = std::size_t{mesh.getIndexCount()} * sizeof(std::uint32_t);
    }

    if (mesh.isDynamic()) {
        source.version = mesh.getVersion();
    }

    return source;
}

// A read that fails leaves the mesh without edges, which the log says, while the wireframe shows the other meshes.
void MeshEdges3D::read(const Mesh3D& mesh, const Source& source) {
    // clang-format off
    device.readBuffer(mesh.getIndexBuffer(), source.offset, source.size, [this, source, id = mesh.getId(), type = mesh.getIndexType()](core::Result<std::vector<std::uint8_t>> bytes) {
        const auto found = entries.find(id);
        if (found == entries.end() || found->second.source != source) {
            return;
        }

        found->second.waits = false;
        if (!bytes.isOk()) {
            core::Log::error("The debug view \"wireframe\" cannot read the triangles of a mesh back from the GPU. {} The view leaves the mesh out.", bytes.getFailure().message);
            return;
        }

        write(found->second, type, std::as_bytes(std::span(bytes.getValue())));
    }, reading.getLifetime());
    // clang-format on
}

void MeshEdges3D::write(Entry& entry, gpu::Device::IndexType type, std::span<const std::byte> indices) {
    if (type == gpu::Device::IndexType::Uint16) {
        packEdges<std::uint16_t>(indices, packed);
    } else {
        packEdges<std::uint32_t>(indices, packed);
    }

    if (entry.edges.isValid() && entry.edges.getSize() == packed.size()) {
        device.writeBuffer(entry.edges, 0, packed);
        return;
    }

    entry.edges = device.createBuffer(packed, {.usage = {.index = true}, .update = graphics::Buffer::Update::Dynamic, .label = "haylen-edges3d", .announcesLoss = false});
}

template <typename Index> void MeshEdges3D::packEdges(std::span<const std::byte> indices, std::vector<std::byte>& edges) {
    constexpr std::array<std::size_t, 6> kEnds{0, 1, 1, 2, 2, 0};
    const std::size_t triangles = indices.size() / (3 * sizeof(Index));
    edges.resize(triangles * kEnds.size() * sizeof(Index));
    std::array<Index, 3> corners{};
    std::array<Index, kEnds.size()> ends{};
    for (std::size_t triangle = 0; triangle < triangles; ++triangle) {
        std::memcpy(corners.data(), indices.data() + triangle * sizeof(corners), sizeof(corners));
        for (std::size_t end = 0; end < kEnds.size(); ++end) {
            ends[end] = corners[kEnds[end]];
        }

        std::memcpy(edges.data() + triangle * sizeof(ends), ends.data(), sizeof(ends));
    }
}

} // namespace haylen::graphics3d
