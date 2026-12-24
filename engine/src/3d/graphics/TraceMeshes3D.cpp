#include "3d/graphics/TraceMeshes3D.hpp"

#include <algorithm>
#include <cstring>
#include <span>
#include <utility>

#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/graphics/Buffer.hpp"
#include "haylen/graphics/Device.hpp"

namespace haylen::graphics3d {

TraceMeshes3D::TraceMeshes3D(graphics::Device& graphics, core::JobSystem& workers) noexcept : device(graphics), jobs(workers) {}

// A mesh that streams asks for its finest level, and is made again when a finer one arrives.
TraceMeshes3D::Found TraceMeshes3D::find(const Mesh3D& mesh, std::uint64_t frame) {
    mesh.requestLevel(0);
    Entry& entry = entries[mesh.getId()];
    entry.frame = frame;
    const Key key = getKey(mesh);
    if (entry.key == key) {
        return entry.found;
    }

    if (entry.making) {
        return {.mesh = entry.found.mesh, .revision = entry.found.revision, .waits = true};
    }

    entry.key = key;
    entry.found.waits = true;
    entry.making = true;
    if (!mesh.isDynamic()) {
        read(mesh, key);
        return entry.found;
    }

    TraceMesh3D::Source source = describe(mesh);
    for (std::size_t buffer = 0; buffer < source.vertices.size(); ++buffer) {
        const std::span<const std::byte> bytes = mesh.getVertexBytes(buffer);
        source.vertices[buffer].assign(bytes.begin(), bytes.end());
    }

    source.indices.assign(mesh.getIndexBytes().begin(), mesh.getIndexBytes().end());
    build(mesh.getId(), key, std::move(source));
    return entry.found;
}

bool TraceMeshes3D::isCurrent(const Mesh3D& mesh, std::uint64_t revision) const noexcept {
    const auto entry = entries.find(mesh.getId());
    return entry != entries.end() && entry->second.key == getKey(mesh) && !entry->second.found.waits && entry->second.found.revision == revision;
}

void TraceMeshes3D::collect(std::uint64_t frame) {
    if (!entries.empty()) {
        std::erase_if(entries, [frame](const auto& entry) { return entry.second.frame + kKeptFrames < frame; });
    }
}

void TraceMeshes3D::clear() noexcept {
    entries.clear();
}

TraceMeshes3D::Key TraceMeshes3D::getKey(const Mesh3D& mesh) noexcept {
    return {
        .vertices = mesh.getVertexBuffers().front().getGpuBuffer().id,
        .indices = mesh.getIndexBuffer().getGpuBuffer().id,
        .firstVertex = mesh.getFirstVertex(),
        .firstIndex = mesh.getFirstIndex(),
        .version = mesh.getVersion(),
    };
}

// The submeshes of the finest level that the GPU holds, cut to the draw range of the mesh.
TraceMesh3D::Source TraceMeshes3D::describe(const Mesh3D& mesh) {
    TraceMesh3D::Source source{
        .vertices = std::vector<std::vector<std::byte>>(mesh.getVertexBuffers().size()),
        .strides = {mesh.getStrides().begin(), mesh.getStrides().end()},
        .attributes = {mesh.getAttributes().begin(), mesh.getAttributes().end()},
        .indexType = mesh.getIndexType(),
        .submeshes = {mesh.getSubmeshes(mesh.getLoadedLevel()).begin(), mesh.getSubmeshes(mesh.getLoadedLevel()).end()},
        .vertexCount = mesh.getVertexCount(),
        .firstVertex = mesh.getFirstVertex(),
    };

    if (const std::optional<Mesh3D::DrawRange>& range = mesh.getDrawRange()) {
        for (MeshData3D::Submesh& submesh : source.submeshes) {
            const std::uint32_t first = std::max(submesh.firstIndex, range->firstIndex);
            const std::uint32_t end = std::min(submesh.firstIndex + submesh.indexCount, range->firstIndex + range->indexCount);
            submesh.firstIndex = first;
            submesh.indexCount = end > first ? end - first : 0U;
        }
    }

    return source;
}

// A mesh of a pool holds a range of the buffers of the pool, and any other mesh the whole of its own, whose last word the bytes of its indices fill.
void TraceMeshes3D::read(const Mesh3D& mesh, const Key& key) {
    const auto reading = std::make_shared<Reading>(Reading{.key = key, .source = describe(mesh), .missing = mesh.getVertexBuffers().size() + 1});
    for (std::size_t buffer = 0; buffer < reading->source.vertices.size(); ++buffer) {
        const auto stride = static_cast<std::size_t>(mesh.getStrides()[buffer]);
        reading->source.vertices[buffer].resize(stride * mesh.getVertexCount());
        readPart(mesh.getId(), reading, mesh.getVertexBuffers()[buffer], stride * mesh.getFirstVertex(), reading->source.vertices[buffer]);
    }

    const graphics::Buffer& indices = mesh.getIndexBuffer();
    const bool pooled = mesh.getPoolId() != 0;
    reading->source.indices.resize(pooled ? std::size_t{mesh.getIndexCount()} * sizeof(std::uint32_t) : indices.getSize());
    readPart(mesh.getId(), reading, indices, pooled ? std::size_t{mesh.getFirstIndex()} * sizeof(std::uint32_t) : 0U, reading->source.indices);
}

void TraceMeshes3D::readPart(std::uint32_t id, const std::shared_ptr<Reading>& reading, const graphics::Buffer& buffer, std::size_t offset, std::vector<std::byte>& target) {
    // clang-format off
    device.readBuffer(buffer, offset, target.size(), [this, id, reading, &target](core::Result<std::vector<std::uint8_t>> bytes) {
        if (bytes.isOk()) {
            std::memcpy(target.data(), bytes.getValue().data(), target.size());
        } else {
            reading->failure = std::move(bytes).getFailure();
        }

        if (--reading->missing > 0) {
            return;
        }

        if (reading->failure) {
            fail(id, reading->key, *reading->failure);
        } else {
            build(id, reading->key, std::move(reading->source));
        }
    }, owner.getLifetime());
    // clang-format on
}

void TraceMeshes3D::build(std::uint32_t id, const Key& key, TraceMesh3D::Source source) {
    // clang-format off
    jobs.run([source = std::move(source)] { return TraceMesh3D::build(source); }, [this, id, key](core::Result<TraceMesh3D> mesh) {
        if (!mesh.isOk()) {
            fail(id, key, mesh.getFailure());
            return;
        }

        if (Entry* const entry = findWaiting(id, key)) {
            entry->found = {.mesh = std::make_shared<const TraceMesh3D>(std::move(mesh).getValue()), .revision = ++revisions};
            entry->making = false;
        }
    }, {.owner = owner.getLifetime()});
    // clang-format on
}

// A mesh that does not come back leaves the traced image without it, which the log says once for each content.
void TraceMeshes3D::fail(std::uint32_t id, const Key& key, const core::Failure& failure) {
    if (Entry* const entry = findWaiting(id, key)) {
        entry->found = {};
        entry->making = false;
        core::Log::error("The path tracing of 3D cannot read a mesh back from the GPU. {} The traced image leaves the mesh out.", failure.message);
    }
}

TraceMeshes3D::Entry* TraceMeshes3D::findWaiting(std::uint32_t id, const Key& key) noexcept {
    const auto found = entries.find(id);
    return found != entries.end() && found->second.key == key && found->second.found.waits ? &found->second : nullptr;
}

} // namespace haylen::graphics3d
