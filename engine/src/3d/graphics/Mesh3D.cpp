#include "haylen/3d/graphics/Mesh3D.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <format>
#include <limits>
#include <numeric>
#include <optional>
#include <span>
#include <stdexcept>
#include <tuple>

#include "3d/graphics/FrustumCut3D.hpp"
#include "3d/graphics/LodLevels3D.hpp"
#include "3d/graphics/LodLimit3D.hpp"
#include "3d/graphics/MeshDeformation3D.hpp"
#include "3d/graphics/MeshMotion3D.hpp"
#include "3d/graphics/MeshPicking3D.hpp"
#include "3d/graphics/MeshStream3D.hpp"
#include "3d/graphics/RepeatSizes3D.hpp"
#include "3d/graphics/ShadowVolume3D.hpp"
#include "3d/graphics/VertexLayout3D.hpp"
#include "haylen/3d/animation/MorphTargets3D.hpp"
#include "haylen/3d/animation/Skin3D.hpp"
#include "haylen/3d/graphics/Features3D.hpp"
#include "haylen/3d/graphics/MeshPool3D.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/debug/ObjectCounter.hpp"
#include "haylen/debug/TrackedObject.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/GpuObject.hpp"

namespace haylen::graphics3d {

// The buffers and the description of a mesh, which every handle shares, with the version of its last change of the vertices, the indices or the draw range. A dynamic mesh of indices of 16 bits keeps their bytes, since its updates write whole words of four bytes, which may hold an index the update does not change. The buffers of a mesh of a pool are those of the pool, whose block tells where its vertices and indices start, and a dynamic one keeps room for the indices that an update moves to its first vertex. A mesh whose buffers change writes its bytes again once a GPU device replaced a lost one.
struct Mesh3D::State final : graphics::Device::Content {
    void write(graphics::Device& device) override;
    void writeBarycentrics(graphics::Device& device, std::uint32_t firstVertex, std::uint32_t count) const;
    void writeDrawArguments(graphics::Device& device) const;

    std::uint32_t id = 0;
    std::uint32_t version = 1;
    bool dynamic = false;
    bool computed = false;
    Layout layout = Layout::Interleaved;
    std::uint32_t vertexCount = 0;
    std::uint32_t indexCount = 0;
    gpu::Device::IndexType indexType = gpu::Device::IndexType::Uint32;
    VertexLayout3D vertices;
    std::shared_ptr<const MeshPool3D::Block> block;
    std::vector<graphics::Buffer> buffers;
    graphics::Buffer indexBuffer;
    graphics::Buffer drawArguments;
    std::vector<MeshData3D::Submesh> submeshes;
    std::vector<MeshData3D::Lod> lods;
    std::vector<LodLimit3D> lodLimits;
    math::Box3D box;
    math::Sphere3D sphere;
    std::uint64_t boundsChange = 0;
    bool placed = false;
    RepeatSizes3D repeatSizes;
    std::optional<DrawRange> drawRange;
    std::unique_ptr<MeshPicking3D> picking;

    // The data of a mesh that keeps it, and whether another holder may read it, so the next update changes a copy.
    std::shared_ptr<KeptData> kept;
    bool keptShared = false;
    std::optional<ShadowVolume> shadowVolume;
    graphics::Buffer contourNormals;

    // Whether the pool of the mesh holds the normals of its contours.
    bool pooledContour = false;

    // The barycentric coordinates of the mesh, or whether its pool holds them, and the bytes of every vertex of a dynamic mesh, which its updates change in place.
    graphics::Buffer barycentrics;
    bool pooledBarycentrics = false;
    std::vector<std::array<std::uint8_t, kBarycentricStride>> stagedBarycentrics;
    Deformation deformation;
    std::vector<JointBounds> jointBounds;
    std::vector<float> morphReaches;
    graphics::GpuObject<gpu::Device::Image> deformationImage;
    std::size_t deformationBytes = 0;
    std::optional<MeshMotion3D> motion;

    // The finest level that the buffers of a streamed mesh hold, and the finest one that the draws asked for since the streaming last looked.
    bool streamed = false;
    std::uint32_t loadedLevel = 0;
    std::atomic<std::uint32_t> askedLevel{kNoLevel};

    // The bytes of every vertex and index of a dynamic mesh as the GPU holds them, which its updates change in place without allocating, and which hold the indices that a write of whole words takes along.
    std::vector<std::vector<std::byte>> staged;
    std::vector<std::byte> indexBytes;

    // The bytes of a mesh of a pool that never changes, the vertices of each buffer and then the indices, and those of the normals of its contours and of its barycentric coordinates.
    std::optional<graphics::ContentCopy> content;
    std::optional<graphics::ContentCopy> contourContent;
    std::optional<graphics::ContentCopy> barycentricContent;

    static constexpr std::uint32_t kNoLevel = std::numeric_limits<std::uint32_t>::max();

    static debug::ObjectCounter& counter;
    debug::TrackedObject tracked{counter};

    // The numbers taken so far, from any thread that makes meshes.
    static std::atomic<std::uint32_t> lastId;
    static std::atomic<std::uint32_t> jointBoundsChanges;
    static std::atomic<std::uint64_t> boundsChanges;
    static std::atomic<std::uint64_t> placedBoundsChanges;
};

debug::ObjectCounter& Mesh3D::State::counter = *new debug::ObjectCounter("Mesh3D", debug::ObjectCounter::Kind::Native);
std::atomic<std::uint32_t> Mesh3D::State::lastId{0};
std::atomic<std::uint32_t> Mesh3D::State::jointBoundsChanges{0};
std::atomic<std::uint64_t> Mesh3D::State::boundsChanges{0};
std::atomic<std::uint64_t> Mesh3D::State::placedBoundsChanges{0};

Mesh3D Mesh3D::create(graphics::Device& device, const MeshData3D& data, const Options& options) {
    data.validate();
    if (data.getVertexCount() > std::numeric_limits<std::uint32_t>::max() || data.getIndexCount() > std::numeric_limits<std::uint32_t>::max()) {
        throw std::invalid_argument("A mesh holds at most 4294967295 vertices and as many indices.");
    }

    if (options.written) {
        checkWritten(device, options);
    }

    if (options.motion) {
        checkMotion(device, data.getVertexCount(), options);
    }

    auto state = std::make_shared<State>();
    state->id = ++State::lastId;
    state->dynamic = options.dynamic;
    state->computed = options.written;
    state->layout = options.pool != nullptr ? options.pool->getLayout() : options.layout;
    state->vertexCount = static_cast<std::uint32_t>(data.getVertexCount());
    state->indexCount = static_cast<std::uint32_t>(data.getIndexCount());
    if (options.pool != nullptr) {
        checkPool(*options.pool, data, options);
    }

    const bool narrow = options.pool == nullptr && state->vertexCount <= kNarrowVertices;
    state->indexType = options.indexType.value_or(narrow ? gpu::Device::IndexType::Uint16 : gpu::Device::IndexType::Uint32);
    if (state->indexType == gpu::Device::IndexType::None) {
        throw std::invalid_argument("The indices of a mesh on the GPU take 16 or 32 bits.");
    }

    if (state->indexType == gpu::Device::IndexType::Uint16 && state->vertexCount > kNarrowVertices) {
        throw std::invalid_argument(std::format("Indices of 16 bits reach {} vertices, but the mesh has {}. Give it indices of 32 bits.", kNarrowVertices, state->vertexCount));
    }

    for (const MeshData3D::Semantic semantic : kAttributes) {
        if (data.has(semantic)) {
            state->vertices.add(semantic, state->layout);
        }
    }

    state->submeshes = data.getSubmeshes();
    state->lods = data.lods;
    state->lodLimits = LodLevels3D::measure(state->submeshes, state->lods);
    std::tie(state->box, state->sphere) = options.bounds ? measureBox(*options.bounds) : MeshData3D::computeBounds(data.positions);
    if (!options.dynamic) {
        state->repeatSizes = RepeatSizes3D(data);
    }

    const Mesh3D mesh(state);
    std::vector<std::vector<std::byte>> vertices(state->vertices.strides.size());
    for (std::size_t buffer = 0; buffer < vertices.size(); ++buffer) {
        vertices[buffer].resize(static_cast<std::size_t>(state->vertices.strides[buffer]) * state->vertexCount);
    }

    std::vector<std::uint32_t> corners(state->indexCount);
    for (std::size_t corner = 0; corner < corners.size(); ++corner) {
        corners[corner] = data.getCorner(corner);
    }

    if (options.pool != nullptr) {
        state->block = options.pool->allocate(device, state->vertexCount, state->indexCount);
    }

    mesh.packVertices(data, vertices, 0);
    std::vector<std::byte> indexBytes = mesh.packIndices(corners);
    mesh.makeBuffers(device, vertices, indexBytes, options);
    if (options.written && state->lods.empty() && mesh.getSubmeshes().size() == 1) {
        mesh.makeDrawArguments(device, options);
    }

    mesh.holdContent(device, std::move(vertices), std::move(indexBytes), options);

    if (options.pickable) {
        state->picking = std::make_unique<MeshPicking3D>(data, std::move(corners), mesh.getSubmeshes());
    }

    mesh.buildDeformation(device, data, options);
    if (options.motion) {
        state->motion.emplace(state->vertexCount, options.written);
        state->deformation = state->motion->describe();
    }

    mesh.buildContourNormals(device, data, options);
    mesh.buildBarycentrics(device, data, options);
    if (options.shadowVolume) {
        mesh.buildShadowVolume(device, data, options);
    }

    if (options.keepData) {
        mesh.keepData(data, options);
    }

    state->tracked.setBytes(mesh.countBytes());
    return mesh;
}

void Mesh3D::holdContent(graphics::Device& device, std::vector<std::vector<std::byte>> vertices, std::vector<std::byte> indices, const Options& options) const {
    if (options.dynamic) {
        state->staged = std::move(vertices);
        state->indexBytes = std::move(indices);
        device.follow(state);
        return;
    }

    if (state->block && options.keepContent) {
        std::vector<std::span<const std::byte>> parts(vertices.begin(), vertices.end());
        parts.emplace_back(indices);
        state->content = device.copyContent(parts);
        device.follow(state);
    }
}

// The buffers of a pool hold the bytes at the place of the mesh, and any other mesh fills its own.
void Mesh3D::State::write(graphics::Device& device) {
    const std::span<const graphics::Buffer> written = block ? block->getVertexBuffers() : std::span<const graphics::Buffer>(buffers);
    const graphics::Buffer& writtenIndices = block ? block->getIndexBuffer() : indexBuffer;
    const std::size_t firstVertex = block ? block->getFirstVertex() : 0U;
    const std::size_t firstIndex = block ? block->getFirstIndex() : 0U;
    const std::vector<std::byte> copied = content ? content->read() : std::vector<std::byte>{};
    std::span<const std::byte> rest(copied);
    for (std::size_t buffer = 0; buffer < written.size(); ++buffer) {
        const std::size_t stride = static_cast<std::size_t>(vertices.strides[buffer]);
        const std::span<const std::byte> bytes = dynamic ? std::span<const std::byte>(staged[buffer]) : rest.first(stride * vertexCount);
        device.writeBuffer(written[buffer], stride * firstVertex, bytes);
        rest = dynamic ? rest : rest.subspan(bytes.size());
    }

    device.writeBuffer(writtenIndices, firstIndex * sizeof(std::uint32_t), dynamic ? std::span<const std::byte>(indexBytes) : rest);
    if (contourContent) {
        block->writeContourNormals(device, contourContent->read());
    }

    if (barycentricContent) {
        block->writeBarycentrics(device, 0, barycentricContent->read());
    } else if (!stagedBarycentrics.empty()) {
        writeBarycentrics(device, 0, vertexCount);
    }

    if (drawArguments.isValid()) {
        writeDrawArguments(device);
    }
}

// One copy of every index, from the first one of the index buffer on.
void Mesh3D::State::writeDrawArguments(graphics::Device& device) const {
    const std::array<std::uint32_t, 5> arguments{indexCount, 1, 0, 0, 0};
    static_assert(sizeof(arguments) == gpu::Device::kIndexedDrawArgumentsSize);
    device.writeBuffer(drawArguments, 0, std::as_bytes(std::span(arguments)));
}

// Writes the bytes that a dynamic mesh keeps of the barycentric coordinates of a range of its vertices.
void Mesh3D::State::writeBarycentrics(graphics::Device& device, std::uint32_t firstVertex, std::uint32_t count) const {
    const std::span<const std::byte> bytes = std::as_bytes(std::span(stagedBarycentrics).subspan(firstVertex, count));
    if (block) {
        block->writeBarycentrics(device, firstVertex, bytes);
    } else {
        device.writeBuffer(barycentrics, static_cast<std::size_t>(firstVertex) * kBarycentricStride, bytes);
    }
}

// The levels of a streamed mesh come back through its streaming. The views and the shadows that drew the mesh while it was empty draw it again, since its version changes.
void Mesh3D::takeContent(const Mesh3D& made) const {
    if (state->streamed) {
        return;
    }

    State& fresh = *made.state;
    if (state->block || fresh.block || state->buffers.size() != fresh.buffers.size() || state->contourNormals.isValid() != fresh.contourNormals.isValid() || state->barycentrics.isValid() != fresh.barycentrics.isValid() || state->shadowVolume.has_value() != fresh.shadowVolume.has_value() || state->deformationImage.isValid() != fresh.deformationImage.isValid()) {
        throw std::invalid_argument("A mesh takes the content of one that was made from the same data with the same options.");
    }

    for (std::size_t buffer = 0; buffer < state->buffers.size(); ++buffer) {
        graphics::Device::restoreBuffer(state->buffers[buffer], fresh.buffers[buffer]);
    }

    graphics::Device::restoreBuffer(state->indexBuffer, fresh.indexBuffer);
    if (state->contourNormals.isValid()) {
        graphics::Device::restoreBuffer(state->contourNormals, fresh.contourNormals);
    }

    if (state->barycentrics.isValid()) {
        graphics::Device::restoreBuffer(state->barycentrics, fresh.barycentrics);
    }

    if (state->shadowVolume) {
        graphics::Device::restoreBuffer(state->shadowVolume->vertices, fresh.shadowVolume->vertices);
        graphics::Device::restoreBuffer(state->shadowVolume->indices, fresh.shadowVolume->indices);
    }

    state->deformationImage = std::move(fresh.deformationImage);
    ++state->version;
}

// The morph targets of the options hold only the vertices they move, which the data spreads over every vertex as its own targets do.
void Mesh3D::keepData(const MeshData3D& data, const Options& options) const {
    state->kept = std::make_shared<KeptData>(KeptData{.data = data});
    if (options.skinWeights != nullptr) {
        state->kept->skinWeights = *options.skinWeights;
    }

    if (options.morphTargets == nullptr) {
        return;
    }

    const std::size_t count = data.getVertexCount();
    // clang-format off
    const auto spread = [count](std::span<const std::uint32_t> vertices, std::span<const math::Vec3> offsets) {
        std::vector<math::Vec3> values(offsets.empty() ? 0 : count);
        for (std::size_t place = 0; place < offsets.size(); ++place) {
            values[vertices[place]] = offsets[place];
        }

        return values;
    };
    // clang-format on
    for (const animation3d::MorphTargets3D::Target& target : options.morphTargets->getTargets()) {
        state->kept->data.morphTargets.push_back({.name = target.name, .positions = spread(target.vertices, target.positions), .normals = spread(target.vertices, target.normals), .tangents = spread(target.vertices, target.tangents)});
    }
}

bool Mesh3D::hasKeptData() const noexcept {
    return state->kept != nullptr;
}

std::shared_ptr<const Mesh3D::KeptData> Mesh3D::getKeptData() const noexcept {
    state->keptShared = true;
    return state->kept;
}

Mesh3D::KeptData& Mesh3D::changeKeptData() const {
    if (state->keptShared) {
        state->kept = std::make_shared<KeptData>(*state->kept);
        state->keptShared = false;
    }

    return *state->kept;
}

// The draws of a pool read every mesh through the same vertex buffers, so each of its meshes holds the attributes of the pool.
void Mesh3D::checkPool(const MeshPool3D& pool, const MeshData3D& data, const Options& options) {
    if (!pool.isValid()) {
        throw std::invalid_argument("The pool of a mesh was never made. Make the pool before the meshes that lie in it.");
    }

    if (!data.joints.empty() || !data.morphTargets.empty() || options.skinWeights != nullptr || options.morphTargets != nullptr) {
        throw std::invalid_argument("A mesh with a skin or morph targets takes no mesh pool. Make it without the option \"pool\".");
    }

    if (options.indexType == gpu::Device::IndexType::Uint16) {
        throw std::invalid_argument("The indices of a mesh pool take 32 bits. Leave the option \"indexType\" out for a mesh of a pool.");
    }

    for (const MeshData3D::Semantic semantic : kAttributes) {
        if (data.has(semantic) != pool.has(semantic)) {
            throw std::invalid_argument(std::format("A mesh of a pool holds the attributes of the pool and no other, so \"{}\" must be {}.", core::EnumNames<MeshData3D::Semantic>::name(semantic), pool.has(semantic) ? "there" : "left out"));
        }
    }
}

// The CPU never sees what a compute program writes, so nothing that it keeps of the vertices would be true.
void Mesh3D::checkWritten(graphics::Device& device, const Options& options) {
    if (!device.getGpu().getCapabilities().compute) {
        throw std::invalid_argument("This device runs no compute programs, so none writes the vertices of a mesh. Make the mesh without the option \"written\".");
    }

    if (!options.dynamic || options.pool != nullptr || options.pickable || options.keepData) {
        throw std::invalid_argument("A mesh whose vertices a compute program writes needs the option \"dynamic\" and takes no \"pool\", \"pickable\" or \"keepData\".");
    }

    if (!options.bounds) {
        throw std::invalid_argument("A mesh whose vertices a compute program writes needs the option \"bounds\", the box around every vertex that the program writes, since only the GPU knows them.");
    }
}

// The motion draws through the variants of the morph targets, which an app that leaves the feature out does not carry.
void Mesh3D::checkMotion(graphics::Device& device, std::size_t vertices, const Options& options) {
    if (!options.dynamic || options.pool != nullptr) {
        throw std::invalid_argument("A mesh that tells the motion of its vertices needs the option \"dynamic\" and takes no \"pool\".");
    }

    if (device.leavesOut(Features3D::kMorphTargets)) {
        throw std::invalid_argument("The option \"motion\" needs the feature of 3D \"morphTargets\", which \"graphics3d.features\" in \"haylen.json\" does not list. Add \"morphTargets\" to \"graphics3d.features\", or set \"motion\" to \"false\".");
    }

    const std::size_t most = MeshMotion3D::countMostVertices(device.getGpu().getCapabilities().maxTextureSize);
    if (vertices > most) {
        throw std::runtime_error(std::format("This device follows the motion of at most {} vertices of a mesh, but the mesh has {}. Split the mesh into smaller meshes, or set \"motion\" to \"false\".", most, vertices));
    }
}

// A device without indirect draws keeps the buffer as storage, so one program writes it on every device.
void Mesh3D::makeDrawArguments(graphics::Device& device, const Options& options) const {
    const graphics::Buffer::Usage usage{.storage = true, .indirect = device.getGpu().getCapabilities().indirectBuffers};
    state->drawArguments = device.createBuffer(gpu::Device::kIndexedDrawArgumentsSize, {.usage = usage, .update = graphics::Buffer::Update::Dynamic, .label = options.label, .announcesLoss = false});
    state->writeDrawArguments(device);
}

// A mesh of a pool writes into its place in the buffers of the pool, and any other mesh makes buffers of its own.
void Mesh3D::makeBuffers(graphics::Device& device, std::span<const std::vector<std::byte>> vertices, std::span<const std::byte> indices, const Options& options) const {
    if (state->block) {
        const std::span<const graphics::Buffer> shared = state->block->getVertexBuffers();
        for (std::size_t buffer = 0; buffer < vertices.size(); ++buffer) {
            device.writeBuffer(shared[buffer], static_cast<std::size_t>(state->vertices.strides[buffer]) * state->block->getFirstVertex(), vertices[buffer]);
        }

        device.writeBuffer(state->block->getIndexBuffer(), static_cast<std::size_t>(state->block->getFirstIndex()) * sizeof(std::uint32_t), indices);
        return;
    }

    const graphics::Buffer::Update update = options.dynamic ? graphics::Buffer::Update::Dynamic : graphics::Buffer::Update::Immutable;
    for (const std::vector<std::byte>& bytes : vertices) {
        state->buffers.push_back(device.createBuffer(bytes, {.usage = {.vertex = true, .storage = options.written, .copySource = !options.dynamic || options.written}, .update = update, .label = options.label, .keepContent = options.keepContent}));
    }

    state->indexBuffer = device.createBuffer(indices, {.usage = {.index = true, .copySource = !options.dynamic}, .update = update, .label = options.label, .keepContent = options.keepContent});
}

void Mesh3D::describe(core::TypeBuilder<Mesh3D>& type) {
    type.name("Mesh3D").validity<&Mesh3D::isValid>();
    type.property<&Mesh3D::getVertexCount>("vertexCount").property<&Mesh3D::getIndexCount>("indexCount");
}

Mesh3D Mesh3D::create(graphics::Device& device, const MeshData3D& data) {
    return create(device, data, Options{});
}

std::uint32_t Mesh3D::getId() const noexcept {
    return state->id;
}

std::uint32_t Mesh3D::getVersion() const noexcept {
    return state->version;
}

const std::optional<Mesh3D::ShadowVolume>& Mesh3D::getShadowVolume() const noexcept {
    return state->shadowVolume;
}

const graphics::Buffer& Mesh3D::getContourNormals() const noexcept {
    return state->pooledContour ? state->block->getContourNormals() : state->contourNormals;
}

void Mesh3D::buildContourNormals(graphics::Device& device, const MeshData3D& data, const Options& options) const {
    if (!options.contour || options.dynamic || device.leavesOut(Features3D::kContours)) {
        return;
    }

    const std::vector<math::Vec3> made = options.contourNormals == nullptr ? data.makeContourNormals() : std::vector<math::Vec3>{};
    const std::vector<math::Vec3>& normals = options.contourNormals == nullptr ? made : *options.contourNormals;
    if (normals.empty()) {
        return;
    }

    if (normals.size() != data.getVertexCount()) {
        throw std::invalid_argument(std::format("The contour normals hold {} vertices, while the mesh has {}.", normals.size(), data.getVertexCount()));
    }

    constexpr float kLargest = std::numeric_limits<std::int16_t>::max();
    std::vector<std::array<std::int16_t, 4>> packed(normals.size());
    static_assert(sizeof(packed.front()) == kContourNormalStride);
    for (std::size_t vertex = 0; vertex < normals.size(); ++vertex) {
        const math::Vec3 normal = normals[vertex];
        packed[vertex] = {static_cast<std::int16_t>(std::lround(normal.x * kLargest)), static_cast<std::int16_t>(std::lround(normal.y * kLargest)), static_cast<std::int16_t>(std::lround(normal.z * kLargest)), 0};
    }

    if (state->block) {
        const std::array<std::span<const std::byte>, 1> normalBytes{std::as_bytes(std::span(packed))};
        state->block->writeContourNormals(device, normalBytes.front());
        state->pooledContour = true;
        if (options.keepContent) {
            state->contourContent = device.copyContent(normalBytes);
        }

        return;
    }

    state->contourNormals = device.createBuffer(std::as_bytes(std::span(packed)), {.usage = {.vertex = true}, .label = options.label, .keepContent = options.keepContent});
}

const graphics::Buffer& Mesh3D::getBarycentrics() const noexcept {
    return state->pooledBarycentrics ? state->block->getBarycentrics() : state->barycentrics;
}

void Mesh3D::buildBarycentrics(graphics::Device& device, const MeshData3D& data, const Options& options) const {
    if (data.barycentrics.empty() || device.leavesOut(Features3D::kWireframes)) {
        return;
    }

    state->stagedBarycentrics.resize(state->vertexCount);
    packBarycentrics(data, 0);
    const std::span<const std::byte> bytes = std::as_bytes(std::span(state->stagedBarycentrics));
    if (state->block) {
        state->block->writeBarycentrics(device, 0, bytes);
        state->pooledBarycentrics = true;
        if (options.keepContent && !options.dynamic) {
            state->barycentricContent = device.copyContent(std::span(&bytes, 1));
        }
    } else {
        const graphics::Buffer::Update update = options.dynamic ? graphics::Buffer::Update::Dynamic : graphics::Buffer::Update::Immutable;
        state->barycentrics = device.createBuffer(bytes, {.usage = {.vertex = true}, .update = update, .label = options.label, .keepContent = options.keepContent});
    }

    if (!options.dynamic) {
        state->stagedBarycentrics = {};
    }
}

void Mesh3D::packBarycentrics(const MeshData3D& data, std::uint32_t firstVertex) const {
    constexpr float kLargest = std::numeric_limits<std::uint8_t>::max();
    for (std::size_t vertex = 0; vertex < data.barycentrics.size(); ++vertex) {
        const math::Vec3 value = data.barycentrics[vertex];
        const std::array<float, 3> shares{std::clamp(value.x, 0.0F, 1.0F), std::clamp(value.y, 0.0F, 1.0F), std::clamp(value.z, 0.0F, 1.0F)};
        state->stagedBarycentrics[firstVertex + vertex] = {static_cast<std::uint8_t>(std::lround(shares[0] * kLargest)), static_cast<std::uint8_t>(std::lround(shares[1] * kLargest)), static_cast<std::uint8_t>(std::lround(shares[2] * kLargest)), 0};
    }
}

// A shadow volume follows the triangles that the mesh was made with, so a mesh whose vertices move on the GPU or through updates keeps none.
void Mesh3D::buildShadowVolume(graphics::Device& device, const MeshData3D& data, const Options& options) const {
    if (options.dynamic || isSkinned() || hasMorphTargets()) {
        throw std::invalid_argument("A dynamic, skinned or morphed mesh keeps no shadow volume, since its vertices move after it is made. Make it without the option \"shadowVolume\".");
    }

    const ShadowVolume3D::Geometry geometry = ShadowVolume3D::build(data);
    state->shadowVolume = ShadowVolume{
        .vertices = device.createBuffer(std::as_bytes(std::span(geometry.vertices)), {.usage = {.vertex = true}, .label = options.label, .keepContent = options.keepContent}),
        .indices = device.createBuffer(std::as_bytes(std::span(geometry.indices)), {.usage = {.index = true}, .label = options.label, .keepContent = options.keepContent}),
        .indexCount = static_cast<std::uint32_t>(geometry.indices.size()),
    };
}

const graphics::Buffer& Mesh3D::getDrawArguments() const noexcept {
    return state->drawArguments;
}

bool Mesh3D::isWritten() const noexcept {
    return state->computed;
}

bool Mesh3D::isDynamic() const noexcept {
    return state->dynamic;
}

bool Mesh3D::isPickable() const noexcept {
    return state->picking != nullptr;
}

void Mesh3D::checkDeformation(std::size_t vertexCount, const animation3d::SkinWeights3D* skinWeights, const animation3d::MorphTargets3D* morphTargets) {
    if (skinWeights != nullptr && skinWeights->getVertexCount() != vertexCount) {
        throw std::invalid_argument(std::format("The skin weights hold {} vertices, while the mesh has {}.", skinWeights->getVertexCount(), vertexCount));
    }

    if (morphTargets != nullptr && morphTargets->getVertexCount() != vertexCount) {
        throw std::invalid_argument(std::format("The morph targets move a mesh of {} vertices, while the mesh has {}.", morphTargets->getVertexCount(), vertexCount));
    }
}

// The joints and the morph targets of the data, or those of the options, reach the deformation image, which a mesh without either goes without.
void Mesh3D::buildDeformation(graphics::Device& device, const MeshData3D& data, const Options& options) const {
    if (options.skinWeights != nullptr && !data.joints.empty()) {
        throw std::invalid_argument("The data of the mesh holds joints and weights of its own, so its options take no skin weights.");
    }

    if (options.morphTargets != nullptr && !data.morphTargets.empty()) {
        throw std::invalid_argument("The data of the mesh holds morph targets of its own, so its options take no morph targets.");
    }

    const std::size_t count = data.getVertexCount();
    checkDeformation(count, options.skinWeights, options.morphTargets);

    std::optional<animation3d::SkinWeights3D> dataSkin{};
    std::optional<animation3d::MorphTargets3D> dataMorphs{};
    if (!data.joints.empty()) {
        dataSkin.emplace(MeshDeformation3D::readSkin(data));
    }

    if (!data.morphTargets.empty()) {
        dataMorphs.emplace(MeshDeformation3D::readMorphs(data));
    }

    const animation3d::SkinWeights3D* skin = dataSkin ? &*dataSkin : options.skinWeights;
    const animation3d::MorphTargets3D* morphs = dataMorphs ? &*dataMorphs : options.morphTargets;
    const bool morphed = morphs != nullptr && morphs->getTargetCount() > 0;
    if (skin == nullptr && !morphed) {
        return;
    }

    if (state->dynamic) {
        throw std::invalid_argument("A dynamic mesh takes no skin and no morph targets, since its updates would move its vertices away from them. Make the mesh without the option \"dynamic\".");
    }

    // The deformation image holds floats that the vertex stages read texel by texel, so it needs a device that samples images of four floats, and as many rows as the images of the device hold.
    const gpu::Device::Capabilities& capabilities = device.getGpu().getCapabilities();
    if (!capabilities.getFormat(gpu::Device::PixelFormat::Rgba32Float).sample) {
        throw std::runtime_error("This device samples no images of four floats, which hold the skin and the morph targets of a mesh, so it draws no skinned or morphed meshes of 3D.");
    }

    MeshDeformation3D::Packed packed = MeshDeformation3D::pack(skin, morphed ? morphs : nullptr, data.positions, MeshDeformation3D::preskins(capabilities));
    if (packed.rows > capabilities.maxTextureSize) {
        throw std::runtime_error(std::format("The skin and the morph targets of the mesh take {} rows of {} texels, past the {} rows of the images of this device. Split the mesh into smaller meshes.", packed.rows, kDeformationWidth, capabilities.maxTextureSize));
    }

    const std::span<const std::byte> bytes = std::as_bytes(std::span(packed.texels));
    const std::array<std::span<const std::byte>, 1> levels{bytes};
    state->deformationImage = device.makeImage({.width = kDeformationWidth, .height = packed.rows, .format = gpu::Device::PixelFormat::Rgba32Float, .kind = gpu::Device::ImageKind::Texture, .levels = levels, .label = "haylen-mesh3d-deformation"}, options.keepContent);
    state->deformationBytes = bytes.size();
    state->deformation = packed.deformation;
    state->jointBounds = std::move(packed.jointBounds);
    state->morphReaches = std::move(packed.morphReaches);
    if (state->picking) {
        state->picking->setDeformation(skin, morphed ? morphs : nullptr);
    }
}

std::optional<Mesh3D::Hit> Mesh3D::raycast(const math::Ray3D& ray) const {
    checkPickable();
    return state->picking->raycast(ray);
}

std::optional<Mesh3D::Hit> Mesh3D::raycast(const math::Ray3D& ray, const Pose& pose) const {
    checkPose(pose);
    return state->picking->raycast(ray, pose);
}

void Mesh3D::raycastAll(const math::Ray3D& ray, std::vector<Hit>& hits) const {
    checkPickable();
    state->picking->raycastAll(ray, hits);
}

void Mesh3D::raycastAll(const math::Ray3D& ray, const Pose& pose, std::vector<Hit>& hits) const {
    checkPose(pose);
    state->picking->raycastAll(ray, pose, hits);
}

bool Mesh3D::isReached(const math::Frustum3D& frustum, const math::Mat4& transform, const Pose& pose, bool whole) const {
    checkPose(pose);
    return state->picking->isReached(FrustumCut3D(frustum, transform), pose, whole);
}

void Mesh3D::checkPose(const Pose& pose) const {
    checkPickable();
    if (pose.palette.size() != state->deformation.jointCount * animation3d::Skin3D::kRowFloats) {
        throw std::invalid_argument(std::format("The palette of a pose holds {} floats for each of the {} joints of the mesh, while {} were given.", animation3d::Skin3D::kRowFloats, state->deformation.jointCount, pose.palette.size()));
    }
}

void Mesh3D::checkPickable() const {
    if (!state->picking) {
        throw std::logic_error("The mesh is not pickable. Make it with the option \"pickable\" to cast rays against it.");
    }
}

Mesh3D::Layout Mesh3D::getLayout() const noexcept {
    return state->layout;
}

std::uint32_t Mesh3D::getVertexCount() const noexcept {
    return state->vertexCount;
}

std::uint32_t Mesh3D::getIndexCount() const noexcept {
    return state->indexCount;
}

gpu::Device::IndexType Mesh3D::getIndexType() const noexcept {
    return state->indexType;
}

bool Mesh3D::drawsAs(const Mesh3D& other) const noexcept {
    if (*this == other) {
        return true;
    }

    const bool attributes = std::ranges::all_of(kAttributes, [this, &other](MeshData3D::Semantic semantic) { return has(semantic) == other.has(semantic); });
    const bool deforms = isSkinned() == other.isSkinned() && hasMorphTargets() == other.hasMorphTargets();
    const bool lines = getContourNormals().isValid() == other.getContourNormals().isValid() && getBarycentrics().isValid() == other.getBarycentrics().isValid();
    return attributes && deforms && lines && getLayout() == other.getLayout() && getIndexType() == other.getIndexType();
}

bool Mesh3D::has(MeshData3D::Semantic semantic) const noexcept {
    if (semantic == MeshData3D::Semantic::Barycentric) {
        return getBarycentrics().isValid();
    }

    return state->vertices.has(semantic);
}

std::span<const Mesh3D::Attribute> Mesh3D::getAttributes() const noexcept {
    return state->vertices.attributes;
}

std::span<const graphics::Buffer> Mesh3D::getVertexBuffers() const noexcept {
    return state->block ? state->block->getVertexBuffers() : std::span<const graphics::Buffer>(state->buffers);
}

std::span<const int> Mesh3D::getStrides() const noexcept {
    return state->vertices.strides;
}

const graphics::Buffer& Mesh3D::getIndexBuffer() const noexcept {
    return state->block ? state->block->getIndexBuffer() : state->indexBuffer;
}

std::span<const std::byte> Mesh3D::getIndexBytes() const noexcept {
    return state->indexBytes;
}

std::span<const std::byte> Mesh3D::getVertexBytes(std::size_t buffer) const noexcept {
    return buffer < state->staged.size() && !state->computed ? std::span<const std::byte>(state->staged[buffer]) : std::span<const std::byte>{};
}

std::uint32_t Mesh3D::getFirstIndex() const noexcept {
    return state->block ? state->block->getFirstIndex() : 0U;
}

std::uint32_t Mesh3D::getFirstVertex() const noexcept {
    return state->block ? state->block->getFirstVertex() : 0U;
}

std::uint32_t Mesh3D::getPoolId() const noexcept {
    return state->block ? state->block->getPoolId() : 0U;
}

MeshPool3D Mesh3D::getPool() const noexcept {
    return state->block ? state->block->getPool() : MeshPool3D{};
}

std::span<const MeshData3D::Submesh> Mesh3D::getSubmeshes() const noexcept {
    return state->submeshes;
}

std::span<const MeshData3D::Lod> Mesh3D::getLods() const noexcept {
    return state->lods;
}

std::span<const LodLimit3D> Mesh3D::getLodLimits() const noexcept {
    return state->lodLimits;
}

std::span<const MeshData3D::Submesh> Mesh3D::getSubmeshes(std::size_t level) const noexcept {
    if (level == 0 || state->lods.empty()) {
        return state->submeshes;
    }
    return state->lods[std::min(level, state->lods.size()) - 1].submeshes;
}

float Mesh3D::getRepeatSize(std::uint32_t material, int set) const noexcept {
    return state->repeatSizes.find(material, set);
}

bool Mesh3D::isSkinned() const noexcept {
    return state->deformation.jointCount > 0;
}

bool Mesh3D::hasMorphTargets() const noexcept {
    return state->deformation.morphTargetCount > 0;
}

const Mesh3D::Deformation& Mesh3D::getDeformation() const noexcept {
    return state->deformation;
}

std::span<const Mesh3D::JointBounds> Mesh3D::getJointBounds() const noexcept {
    return state->jointBounds;
}

std::span<const float> Mesh3D::getMorphReaches() const noexcept {
    return state->morphReaches;
}

gpu::Device::Image Mesh3D::getDeformationImage() const noexcept {
    return state->motion ? state->motion->getImage() : state->deformationImage.get();
}

bool Mesh3D::isStreamed() const noexcept {
    return state->streamed;
}

std::uint32_t Mesh3D::getLoadedLevel() const noexcept {
    return state->loadedLevel;
}

void Mesh3D::requestLevel(std::uint32_t level) const noexcept {
    if (!state->streamed) {
        return;
    }

    std::uint32_t asked = state->askedLevel.load(std::memory_order_relaxed);
    bool stored = level >= asked;
    while (!stored) {
        stored = state->askedLevel.compare_exchange_weak(asked, level, std::memory_order_relaxed) || level >= asked;
    }
}

std::optional<std::uint32_t> Mesh3D::takeRequest() const noexcept {
    const std::uint32_t asked = state->askedLevel.exchange(State::kNoLevel, std::memory_order_relaxed);
    return asked != State::kNoLevel ? std::optional(asked) : std::nullopt;
}

void Mesh3D::beginStreaming(const MeshStream3D& stream, std::uint32_t level) const {
    const math::Box3D& box = stream.getBox();
    const std::array<math::Vec3, 2> corners{math::Vec3::min(box.min, state->box.min), math::Vec3::max(box.max, state->box.max)};
    std::tie(state->box, state->sphere) = MeshData3D::computeBounds(corners);
    state->morphReaches.assign(stream.getMorphReaches().begin(), stream.getMorphReaches().end());
    state->streamed = true;
    state->loadedLevel = level;
}

void Mesh3D::exchange(const Mesh3D& other, std::uint32_t level) const {
    State& theirs = *other.state;
    growJointBounds(theirs.jointBounds);
    std::ranges::transform(state->morphReaches, theirs.morphReaches, state->morphReaches.begin(), [](float held, float reach) { return std::max(held, reach); });
    std::swap(state->vertexCount, theirs.vertexCount);
    std::swap(state->indexCount, theirs.indexCount);
    std::swap(state->buffers, theirs.buffers);
    std::swap(state->indexBuffer, theirs.indexBuffer);
    std::swap(state->submeshes, theirs.submeshes);
    std::swap(state->lods, theirs.lods);
    std::swap(state->lodLimits, theirs.lodLimits);
    std::swap(state->repeatSizes, theirs.repeatSizes);
    std::swap(state->contourNormals, theirs.contourNormals);
    std::swap(state->barycentrics, theirs.barycentrics);
    std::swap(state->deformation, theirs.deformation);
    std::swap(state->deformationImage, theirs.deformationImage);
    std::swap(state->deformationBytes, theirs.deformationBytes);
    state->loadedLevel = level;
    state->tracked.setBytes(countBytes());
    theirs.tracked.setBytes(other.countBytes());
    ++state->version;
}

// A coarse level may leave out every vertex of a joint, such as those of a finger, so a finer one brings joints that had no sphere.
void Mesh3D::growJointBounds(std::span<const JointBounds> others) const {
    bool grown = false;
    for (const JointBounds& other : others) {
        const auto place = std::ranges::lower_bound(state->jointBounds, other.joint, {}, &JointBounds::joint);
        if (place == state->jointBounds.end() || place->joint != other.joint) {
            state->jointBounds.insert(place, other);
            grown = true;
            continue;
        }

        const math::Sphere3D joined = joinSpheres(place->sphere, other.sphere);
        grown = grown || joined != place->sphere;
        place->sphere = joined;
    }

    if (grown) {
        ++State::jointBoundsChanges;
    }
}

// The smallest sphere around both, which is one of them where it holds the other.
math::Sphere3D Mesh3D::joinSpheres(const math::Sphere3D& first, const math::Sphere3D& second) noexcept {
    const math::Vec3 way = second.center - first.center;
    const float distance = way.getLength();
    if (distance + second.radius <= first.radius) {
        return first;
    }

    if (distance + first.radius <= second.radius) {
        return second;
    }

    const float radius = (distance + first.radius + second.radius) * 0.5F;
    return {.center = first.center + way * ((radius - first.radius) / distance), .radius = radius};
}

std::uint32_t Mesh3D::getJointBoundsChanges() noexcept {
    return State::jointBoundsChanges.load(std::memory_order_relaxed);
}

std::uint64_t Mesh3D::getBoundsChanges() noexcept {
    return State::boundsChanges.load(std::memory_order_relaxed);
}

std::uint64_t Mesh3D::getBoundsChange() const noexcept {
    return state->boundsChange;
}

std::uint64_t Mesh3D::getPlacedBoundsChanges() noexcept {
    return State::placedBoundsChanges.load(std::memory_order_relaxed);
}

void Mesh3D::notePlaced() const noexcept {
    state->placed = true;
}

std::size_t Mesh3D::countBytes() const noexcept {
    std::size_t bytes = state->deformationBytes + (state->motion ? state->motion->countBytes() : 0);
    for (const graphics::Buffer& buffer : state->buffers) {
        bytes += buffer.getSize();
    }

    for (const graphics::Buffer& buffer : {state->indexBuffer, state->contourNormals, state->barycentrics}) {
        bytes += buffer.isValid() ? buffer.getSize() : 0;
    }

    if (state->shadowVolume) {
        bytes += state->shadowVolume->vertices.getSize() + state->shadowVolume->indices.getSize();
    }

    return bytes;
}

const math::Box3D& Mesh3D::getBox() const noexcept {
    return state->box;
}

const math::Sphere3D& Mesh3D::getSphere() const noexcept {
    return state->sphere;
}

void Mesh3D::setBounds(const math::Box3D& box) {
    const auto [measured, sphere] = measureBox(box);
    if (measured == state->box && sphere == state->sphere) {
        return;
    }

    state->box = measured;
    state->sphere = sphere;
    State::placedBoundsChanges += state->placed && state->boundsChange == 0 ? 1U : 0U;
    state->boundsChange = ++State::boundsChanges;
}

std::pair<math::Box3D, math::Sphere3D> Mesh3D::measureBox(const math::Box3D& box) {
    if (!(box.min.isFinite() && box.max.isFinite() && box.min.x <= box.max.x && box.min.y <= box.max.y && box.min.z <= box.max.z)) {
        throw std::invalid_argument("The bounds of a mesh must be a finite box whose largest corner lies on no axis below its smallest corner.");
    }

    const std::array<math::Vec3, 2> corners{box.min, box.max};
    return MeshData3D::computeBounds(corners);
}

const std::optional<Mesh3D::DrawRange>& Mesh3D::getDrawRange() const noexcept {
    return state->drawRange;
}

void Mesh3D::markWritten() {
    if (!state->computed) {
        throw std::logic_error("No compute program writes the vertices of the mesh. Make the mesh with \"written\" set to true.");
    }

    ++state->version;
}

graphics::Texture Mesh3D::beginMotion(graphics::Device& device) {
    if (!state->computed || !state->motion) {
        throw std::logic_error("No compute program writes the motion of the vertices of the mesh. Make the mesh with \"written\" and \"motion\" set to true.");
    }

    graphics::Texture image = state->motion->beginWrite(device);
    state->tracked.setBytes(countBytes());
    return image;
}

void Mesh3D::clearMotion() {
    if (state->motion) {
        state->motion->clear();
    }
}

bool Mesh3D::hasMotion() const noexcept {
    return state->motion && state->motion->hasMoved();
}

void Mesh3D::followMotion(bool follows) const noexcept {
    if (state->motion) {
        state->motion->beginFrame(follows);
    }
}

void Mesh3D::setDrawRange(const std::optional<DrawRange>& value) {
    if (state->streamed) {
        throw std::logic_error("A mesh that streams its levels of detail takes no draw range, since its triangles come and go with its levels. Load the model without the option \"stream\".");
    }

    if (value && (value->firstIndex % 3 != 0 || value->indexCount % 3 != 0 || std::uint64_t{value->firstIndex} + value->indexCount > state->indexCount)) {
        throw std::invalid_argument(std::format("The draw range of a mesh must take whole triangles within its {} indices.", state->indexCount));
    }

    state->drawRange = value;
    ++state->version;
}

void Mesh3D::updateVertices(graphics::Device& device, const MeshData3D& data, std::uint32_t firstVertex) {
    checkUpdate("vertices");
    data.validateVertices();
    for (const MeshData3D::Semantic semantic : kAttributes) {
        if (data.has(semantic) != has(semantic)) {
            throw std::invalid_argument(std::format("An update of the vertices of a mesh holds the attributes of the mesh and no other, so \"{}\" must be {}.", core::EnumNames<MeshData3D::Semantic>::name(semantic), has(semantic) ? "there" : "left out"));
        }
    }

    const bool barycentrics = data.has(MeshData3D::Semantic::Barycentric);
    if (barycentrics && !has(MeshData3D::Semantic::Barycentric)) {
        throw std::invalid_argument("An update of the vertices of a mesh brings barycentric coordinates, which the mesh lacks. Make the mesh with them, or leave them out of the update.");
    }

    const std::size_t count = data.getVertexCount();
    if (std::uint64_t{firstVertex} + count > state->vertexCount) {
        throw std::invalid_argument(std::format("An update of {} vertices from the vertex {} reaches past the {} vertices of the mesh.", count, firstVertex, state->vertexCount));
    }

    if (state->picking) {
        state->picking->updateVertices(data, firstVertex);
    }

    if (state->kept) {
        // The mesh keeps no values of an attribute that it lacks.
        // clang-format off
        const auto keep = [first = static_cast<std::ptrdiff_t>(firstVertex)](const auto& values, auto& target) {
            if (!values.empty()) {
                std::ranges::copy(values, target.begin() + first);
            }
        };
        // clang-format on

        MeshData3D& kept = changeKeptData().data;
        keep(data.positions, kept.positions);
        keep(data.normals, kept.normals);
        keep(data.tangents, kept.tangents);
        keep(data.uv0, kept.uv0);
        keep(data.uv1, kept.uv1);
        keep(data.colors, kept.colors);
        keep(data.barycentrics, kept.barycentrics);
    }

    // The bytes of the mesh still hold the old places here, which lead the vertex.
    if (state->motion) {
        const auto stride = static_cast<std::size_t>(state->vertices.strides.front());
        state->motion->add(device, firstVertex, data.positions, std::span(state->staged.front()).subspan(stride * firstVertex), stride);
        state->tracked.setBytes(countBytes());
    }

    packVertices(data, state->staged, firstVertex);
    const std::span<const graphics::Buffer> written = getVertexBuffers();
    const std::size_t base = state->block ? state->block->getFirstVertex() : 0U;
    for (std::size_t buffer = 0; buffer < state->staged.size(); ++buffer) {
        const auto stride = static_cast<std::size_t>(state->vertices.strides[buffer]);
        device.writeBuffer(written[buffer], stride * (base + firstVertex), std::span(state->staged[buffer]).subspan(stride * firstVertex, stride * count));
    }

    if (barycentrics) {
        packBarycentrics(data, firstVertex);
        state->writeBarycentrics(device, firstVertex, static_cast<std::uint32_t>(count));
    }

    ++state->version;
}

// Indices of 16 bits write the whole words that hold them, from the bytes the mesh keeps.
void Mesh3D::updateIndices(graphics::Device& device, std::span<const std::uint32_t> values, std::uint32_t firstIndex) {
    checkUpdate("indices");
    if (std::uint64_t{firstIndex} + values.size() > state->indexCount) {
        throw std::invalid_argument(std::format("An update of {} indices from the index {} reaches past the {} indices of the mesh.", values.size(), firstIndex, state->indexCount));
    }

    for (std::size_t place = 0; place < values.size(); ++place) {
        if (values[place] >= state->vertexCount) {
            throw std::invalid_argument(std::format("The index at place {} of an update of a mesh names a vertex past the last of its {} vertices.", place + 1, state->vertexCount));
        }
    }

    if (state->picking) {
        state->picking->updateIndices(values, firstIndex);
    }

    // The mesh of data without indices takes its vertices in order until an update names others.
    if (state->kept) {
        MeshData3D& kept = changeKeptData().data;
        if (kept.indices.empty()) {
            kept.indices.resize(state->indexCount);
            std::iota(kept.indices.begin(), kept.indices.end(), 0U);
        }

        std::ranges::copy(values, kept.indices.begin() + static_cast<std::ptrdiff_t>(firstIndex));
    }

    ++state->version;
    const std::size_t size = getIndexSize();
    writeIndices(values, state->indexBytes.data() + firstIndex * size);
    const std::size_t begin = firstIndex * size / 4 * 4;
    const std::size_t end = ((firstIndex + values.size()) * size + 3) / 4 * 4;
    const std::size_t first = state->block ? state->block->getFirstIndex() * sizeof(std::uint32_t) : 0U;
    device.writeBuffer(getIndexBuffer(), first + begin, std::span(state->indexBytes).subspan(begin, end - begin));
}

std::size_t Mesh3D::getIndexSize() const noexcept {
    return state->indexType == gpu::Device::IndexType::Uint16 ? sizeof(std::uint16_t) : sizeof(std::uint32_t);
}

void Mesh3D::packVertices(const MeshData3D& data, std::span<std::vector<std::byte>> buffers, std::uint32_t firstVertex) const {
    for (std::size_t vertex = 0; vertex < data.getVertexCount(); ++vertex) {
        for (const Attribute& attribute : state->vertices.attributes) {
            const auto buffer = static_cast<std::size_t>(attribute.buffer);
            std::byte* target = buffers[buffer].data() + (firstVertex + vertex) * static_cast<std::size_t>(state->vertices.strides[buffer]) + static_cast<std::size_t>(attribute.offset);
            writeValue(data, attribute.semantic, vertex, target);
        }
    }
}

// The bytes of indices of 16 bits round up to whole words of four bytes, which the updates of a dynamic mesh write.
std::vector<std::byte> Mesh3D::packIndices(std::span<const std::uint32_t> values) const {
    std::vector<std::byte> bytes((values.size() * getIndexSize() + 3) / 4 * 4);
    writeIndices(values, bytes.data());
    return bytes;
}

// The indices of a mesh of a pool count from the first vertex of the pool, and take 32 bits.
void Mesh3D::writeIndices(std::span<const std::uint32_t> values, std::byte* target) const {
    if (state->indexType == gpu::Device::IndexType::Uint16) {
        for (std::size_t place = 0; place < values.size(); ++place) {
            const auto value = static_cast<std::uint16_t>(values[place]);
            std::memcpy(target + place * sizeof(value), &value, sizeof(value));
        }

        return;
    }

    const std::uint32_t base = state->block ? state->block->getFirstVertex() : 0U;
    for (std::size_t place = 0; place < values.size(); ++place) {
        const std::uint32_t value = values[place] + base;
        std::memcpy(target + place * sizeof(value), &value, sizeof(value));
    }
}

// The engine keeps vectors as their floats one after another, the layout of the vertex formats.
void Mesh3D::writeValue(const MeshData3D& data, MeshData3D::Semantic semantic, std::size_t vertex, std::byte* target) {
    static_assert(sizeof(math::Vec2) == 2 * sizeof(float) && sizeof(math::Vec3) == 3 * sizeof(float) && sizeof(math::Vec4) == 4 * sizeof(float));
    switch (semantic) {
    case MeshData3D::Semantic::Position:
        std::memcpy(target, &data.positions[vertex], sizeof(math::Vec3));
        return;
    case MeshData3D::Semantic::Normal:
        std::memcpy(target, &data.normals[vertex], sizeof(math::Vec3));
        return;
    case MeshData3D::Semantic::Tangent:
        std::memcpy(target, &data.tangents[vertex], sizeof(math::Vec4));
        return;
    case MeshData3D::Semantic::Uv0:
        std::memcpy(target, &data.uv0[vertex], sizeof(math::Vec2));
        return;
    case MeshData3D::Semantic::Uv1:
        std::memcpy(target, &data.uv1[vertex], sizeof(math::Vec2));
        return;
    case MeshData3D::Semantic::Color: {
        const math::Color& color = data.colors[vertex];
        const std::array<float, 4> numbers{color.r, color.g, color.b, color.a};
        std::memcpy(target, numbers.data(), sizeof(numbers));
        return;
    }
    case MeshData3D::Semantic::Joints:
    case MeshData3D::Semantic::Weights:
    case MeshData3D::Semantic::Barycentric:
        return;
    }
}

void Mesh3D::checkUpdate(const char* what) const {
    if (!state->dynamic) {
        throw std::logic_error(std::format("Only a dynamic mesh takes new {}. Make the mesh with \"dynamic\" set to true.", what));
    }
}

} // namespace haylen::graphics3d
