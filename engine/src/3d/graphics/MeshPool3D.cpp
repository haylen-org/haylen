#include "haylen/3d/graphics/MeshPool3D.hpp"

#include <algorithm>
#include <atomic>
#include <format>
#include <iterator>
#include <limits>
#include <map>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include "3d/graphics/VertexLayout3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/debug/ObjectCounter.hpp"
#include "haylen/debug/TrackedObject.hpp"
#include "haylen/graphics/Device.hpp"

namespace haylen::graphics3d {

// The buffers of a pool with the free ranges of their vertices and their indices, which the handles of its meshes give back from any thread.
struct MeshPool3D::State {
    // The free ranges of a buffer, each its first element with its count, none of which touches the next.
    struct Ranges {
        std::map<std::uint32_t, std::uint32_t> free{};
        std::uint32_t capacity = 0;
        std::uint32_t used = 0;

        // Takes the first free range that holds the count.
        [[nodiscard]] std::optional<std::uint32_t> take(std::uint32_t count) {
            const auto found = std::ranges::find_if(free, [count](const auto& range) { return range.second >= count; });
            if (found == free.end()) {
                return std::nullopt;
            }

            const auto [first, room] = *found;
            free.erase(found);
            if (room > count) {
                free.emplace(first + count, room - count);
            }

            used += count;
            return first;
        }

        void give(std::uint32_t first, std::uint32_t count) {
            used -= count;
            insert(first, count);
        }

        // Joins a range that became free with the free ranges that touch it.
        void insert(std::uint32_t first, std::uint32_t count) {
            const auto next = free.lower_bound(first);
            if (next != free.end() && first + count == next->first) {
                count += next->second;
                free.erase(next);
            }

            const auto after = free.lower_bound(first);
            if (after != free.begin()) {
                const auto before = std::prev(after);
                if (before->first + before->second == first) {
                    before->second += count;
                    return;
                }
            }

            free.emplace(first, count);
        }

        void grow(std::uint32_t value) {
            insert(capacity, value - capacity);
            capacity = value;
        }

        // The capacity that holds the count after the last elements that are taken, at least twice the one before.
        [[nodiscard]] std::uint32_t getGrown(std::uint32_t count) const {
            std::uint64_t taken = capacity;
            if (!free.empty()) {
                const auto& [first, room] = *free.rbegin();
                taken = first + room == capacity ? first : capacity;
            }

            const std::uint64_t needed = taken + count;
            if (needed > std::numeric_limits<std::uint32_t>::max()) {
                throw std::length_error("A mesh pool holds at most 4294967295 vertices and as many indices. Spread its meshes over several pools.");
            }

            const std::uint64_t doubled = std::uint64_t{capacity} * 2;
            return static_cast<std::uint32_t>(std::min<std::uint64_t>(std::max(needed, doubled), std::numeric_limits<std::uint32_t>::max()));
        }
    };

    std::uint32_t id = 0;
    Mesh3D::Layout layout = Mesh3D::Layout::Interleaved;
    VertexLayout3D vertices;
    std::vector<graphics::Buffer> buffers;
    graphics::Buffer indexBuffer;
    graphics::Buffer contourNormals;
    graphics::Buffer barycentrics;
    std::string label;

    mutable std::mutex mutex;
    Ranges vertexRanges;
    Ranges indexRanges;
    std::size_t meshCount = 0;

    static debug::ObjectCounter& counter;
    debug::TrackedObject tracked{counter};

    // The numbers taken so far, from any thread that makes pools, where 0 names no pool.
    static std::atomic<std::uint32_t> lastId;

    // Makes a buffer of the bytes that keeps the bytes of the one before it.
    [[nodiscard]] graphics::Buffer grow(graphics::Device& device, const graphics::Buffer& before, std::size_t bytes, bool index) const {
        graphics::Buffer grown = device.createBuffer(bytes, {.usage = {.vertex = !index, .index = index, .copySource = true, .copyDestination = true}, .update = graphics::Buffer::Update::Dynamic, .label = label, .announcesLoss = false});
        if (before.isValid()) {
            device.copyBuffer(before, 0, grown, 0, before.getSize());
        }

        return grown;
    }

    void growVertices(graphics::Device& device, std::uint32_t capacity) {
        std::vector<graphics::Buffer> grown;
        for (std::size_t buffer = 0; buffer < vertices.strides.size(); ++buffer) {
            const graphics::Buffer before = buffer < buffers.size() ? buffers[buffer] : graphics::Buffer{};
            grown.push_back(grow(device, before, static_cast<std::size_t>(vertices.strides[buffer]) * capacity, false));
        }

        if (contourNormals.isValid()) {
            contourNormals = grow(device, contourNormals, std::size_t{capacity} * Mesh3D::kContourNormalStride, false);
        }

        if (barycentrics.isValid()) {
            barycentrics = grow(device, barycentrics, std::size_t{capacity} * Mesh3D::kBarycentricStride, false);
        }

        buffers = std::move(grown);
        vertexRanges.grow(capacity);
        measure();
    }

    void growIndices(graphics::Device& device, std::uint32_t capacity) {
        indexBuffer = grow(device, indexBuffer, std::size_t{capacity} * sizeof(std::uint32_t), true);
        indexRanges.grow(capacity);
        measure();
    }

    void measure() noexcept {
        std::size_t bytes = 0;
        for (const graphics::Buffer& buffer : buffers) {
            bytes += buffer.getSize();
        }

        for (const graphics::Buffer& buffer : {indexBuffer, contourNormals, barycentrics}) {
            bytes += buffer.isValid() ? buffer.getSize() : 0;
        }

        tracked.setBytes(bytes);
    }
};

debug::ObjectCounter& MeshPool3D::State::counter = *new debug::ObjectCounter("MeshPool3D", debug::ObjectCounter::Kind::Native);
std::atomic<std::uint32_t> MeshPool3D::State::lastId{0};

MeshPool3D::Block::Block(std::shared_ptr<State> pool, std::uint32_t vertex, std::uint32_t vertices, std::uint32_t index, std::uint32_t indices) noexcept : state(std::move(pool)), firstVertex(vertex), vertexCount(vertices), firstIndex(index), indexCount(indices) {}

MeshPool3D::Block::~Block() {
    const std::scoped_lock lock(state->mutex);
    state->vertexRanges.give(firstVertex, vertexCount);
    state->indexRanges.give(firstIndex, indexCount);
    --state->meshCount;
}

MeshPool3D MeshPool3D::Block::getPool() const noexcept {
    return MeshPool3D(state);
}

std::span<const graphics::Buffer> MeshPool3D::Block::getVertexBuffers() const noexcept {
    return state->buffers;
}

const graphics::Buffer& MeshPool3D::Block::getIndexBuffer() const noexcept {
    return state->indexBuffer;
}

const graphics::Buffer& MeshPool3D::Block::getContourNormals() const noexcept {
    return state->contourNormals;
}

void MeshPool3D::Block::writeContourNormals(graphics::Device& device, std::span<const std::byte> normals) const {
    if (!state->contourNormals.isValid()) {
        const std::scoped_lock lock(state->mutex);
        state->contourNormals = state->grow(device, {}, std::size_t{state->vertexRanges.capacity} * Mesh3D::kContourNormalStride, false);
        state->measure();
    }

    device.writeBuffer(state->contourNormals, std::size_t{firstVertex} * Mesh3D::kContourNormalStride, normals);
}

const graphics::Buffer& MeshPool3D::Block::getBarycentrics() const noexcept {
    return state->barycentrics;
}

void MeshPool3D::Block::writeBarycentrics(graphics::Device& device, std::uint32_t vertex, std::span<const std::byte> values) const {
    if (!state->barycentrics.isValid()) {
        const std::scoped_lock lock(state->mutex);
        state->barycentrics = state->grow(device, {}, std::size_t{state->vertexRanges.capacity} * Mesh3D::kBarycentricStride, false);
        state->measure();
    }

    device.writeBuffer(state->barycentrics, (std::size_t{firstVertex} + vertex) * Mesh3D::kBarycentricStride, values);
}

std::uint32_t MeshPool3D::Block::getPoolId() const noexcept {
    return state->id;
}

MeshPool3D MeshPool3D::create(graphics::Device& device, const Options& options) {
    auto state = std::make_shared<State>();
    state->id = ++State::lastId;
    state->layout = options.layout;
    state->label = options.label.empty() ? "haylen-mesh-pool3d" : std::string(options.label);
    for (const MeshData3D::Semantic semantic : options.attributes) {
        const std::string_view name = core::EnumNames<MeshData3D::Semantic>::name(semantic);
        if (semantic == MeshData3D::Semantic::Barycentric) {
            throw std::invalid_argument("The attributes of a mesh pool take no \"barycentric\", since the pool holds the coordinates of each mesh that brings some. Leave it out.");
        }

        if (std::ranges::find(Mesh3D::kAttributes, semantic) == Mesh3D::kAttributes.end()) {
            throw std::invalid_argument(std::format("A mesh pool takes no \"{}\", since a skinned mesh keeps buffers of its own. Make such a mesh without a pool.", name));
        }

        if (std::ranges::count(options.attributes, semantic) > 1) {
            throw std::invalid_argument(std::format("The attributes of a mesh pool name \"{}\" more than once.", name));
        }
    }

    for (const MeshData3D::Semantic semantic : Mesh3D::kAttributes) {
        if (std::ranges::find(options.attributes, semantic) != options.attributes.end()) {
            state->vertices.add(semantic, options.layout);
        }
    }

    if (!state->vertices.has(MeshData3D::Semantic::Position)) {
        throw std::invalid_argument("The attributes of a mesh pool must hold \"position\", which every mesh has.");
    }

    state->growVertices(device, std::max(options.vertices, 3U));
    state->growIndices(device, std::max(options.indices, 3U));
    return MeshPool3D(std::move(state));
}

MeshPool3D MeshPool3D::create(graphics::Device& device) {
    return create(device, Options{});
}

Mesh3D::Layout MeshPool3D::getLayout() const noexcept {
    return state->layout;
}

bool MeshPool3D::has(MeshData3D::Semantic semantic) const noexcept {
    return state->vertices.has(semantic);
}

std::span<const Mesh3D::Attribute> MeshPool3D::getAttributes() const noexcept {
    return state->vertices.attributes;
}

std::span<const int> MeshPool3D::getStrides() const noexcept {
    return state->vertices.strides;
}

std::size_t MeshPool3D::getMeshCount() const noexcept {
    const std::scoped_lock lock(state->mutex);
    return state->meshCount;
}

std::uint32_t MeshPool3D::getVertexCount() const noexcept {
    const std::scoped_lock lock(state->mutex);
    return state->vertexRanges.used;
}

std::uint32_t MeshPool3D::getIndexCount() const noexcept {
    const std::scoped_lock lock(state->mutex);
    return state->indexRanges.used;
}

std::uint32_t MeshPool3D::getVertexCapacity() const noexcept {
    const std::scoped_lock lock(state->mutex);
    return state->vertexRanges.capacity;
}

std::uint32_t MeshPool3D::getIndexCapacity() const noexcept {
    const std::scoped_lock lock(state->mutex);
    return state->indexRanges.capacity;
}

// The writes of the frame thread reach the GPU in their order among the passes, so a place that a mesh gave back takes the vertices of another one at once, after the passes that still read the first.
std::shared_ptr<const MeshPool3D::Block> MeshPool3D::allocate(graphics::Device& device, std::uint32_t vertices, std::uint32_t indices) const {
    const std::scoped_lock lock(state->mutex);
    std::optional<std::uint32_t> firstVertex = state->vertexRanges.take(vertices);
    if (!firstVertex) {
        state->growVertices(device, state->vertexRanges.getGrown(vertices));
        firstVertex = state->vertexRanges.take(vertices);
    }

    std::optional<std::uint32_t> firstIndex = state->indexRanges.take(indices);
    if (!firstIndex) {
        try {
            state->growIndices(device, state->indexRanges.getGrown(indices));
        } catch (...) {
            state->vertexRanges.give(*firstVertex, vertices);
            throw;
        }

        firstIndex = state->indexRanges.take(indices);
    }

    ++state->meshCount;
    return std::make_shared<const Block>(state, *firstVertex, vertices, *firstIndex, indices);
}

} // namespace haylen::graphics3d
