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
#include "3d/graphics/MeshDeformation3D.hpp"
#include "3d/graphics/MeshPicking3D.hpp"
#include "3d/graphics/MeshStream3D.hpp"
#include "3d/graphics/RepeatSizes3D.hpp"
#include "3d/graphics/ShadowVolume3D.hpp"
#include "3d/graphics/VertexLayout3D.hpp"
#include "haylen/3d/animation/MorphTargets3D.hpp"
#include "haylen/3d/animation/Skin3D.hpp"
#include "haylen/3d/graphics/Features3D.hpp"
#include "haylen/3d/graphics/MeshPool3D.hpp"
#include "haylen/debug/ObjectCounter.hpp"
#include "haylen/debug/TrackedObject.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/GpuObject.hpp"

namespace haylen::graphics3d {

// The buffers and the description of a mesh, which every handle shares, with the version of its last change of the vertices, the indices or the draw range. A dynamic mesh of indices of 16 bits keeps their bytes, since its updates write whole words of four bytes, which may hold an index the update does not change. The buffers of a mesh of a pool are those of the pool, whose block tells where its vertices and indices start, and a dynamic one keeps room for the indices that an update moves to its first vertex.
struct Mesh3D::State {
    std::uint32_t id = 0;
    std::uint32_t version = 1;
    bool dynamic = false;
    Layout layout = Layout::Interleaved;
    std::uint32_t vertexCount = 0;
    std::uint32_t indexCount = 0;
    gpu::Device::IndexType indexType = gpu::Device::IndexType::Uint32;
    VertexLayout3D vertices;
    std::shared_ptr<const MeshPool3D::Block> block;
    std::vector<graphics::Buffer> buffers;
    graphics::Buffer indexBuffer;
    std::vector<std::byte> indexBytes;
    std::vector<std::uint32_t> placedIndices;
    std::vector<MeshData3D::Submesh> submeshes;
    std::vector<MeshData3D::Lod> lods;
    math::Box3D box;
    math::Sphere3D sphere;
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

    // The barycentric coordinates of the mesh, or whether its pool holds them, and their bytes for each update of a dynamic mesh.
    graphics::Buffer barycentrics;
    bool pooledBarycentrics = false;
    std::vector<std::array<std::uint8_t, kBarycentricStride>> stagedBarycentrics;
    Deformation deformation;
    std::vector<JointBounds> jointBounds;
    std::vector<float> morphReaches;
    graphics::GpuObject<gpu::Device::Image> deformationImage;
    std::size_t deformationBytes = 0;

    // The finest level that the buffers of a streamed mesh hold, and the finest one that the draws asked for since the streaming last looked.
    bool streamed = false;
    std::uint32_t loadedLevel = 0;
    std::atomic<std::uint32_t> askedLevel{kNoLevel};

    // The bytes of the vertices of a dynamic mesh, which hold every vertex from its creation, so its updates pack into them without allocating.
    std::vector<std::vector<std::byte>> staged;

    static constexpr std::uint32_t kNoLevel = std::numeric_limits<std::uint32_t>::max();

    static debug::ObjectCounter& counter;
    debug::TrackedObject tracked{counter};

    // The numbers taken so far, from any thread that makes meshes.
    static std::atomic<std::uint32_t> lastId;
    static std::atomic<std::uint32_t> jointBoundsChanges;
};

debug::ObjectCounter& Mesh3D::State::counter = *new debug::ObjectCounter("Mesh3D", debug::ObjectCounter::Kind::Native);
std::atomic<std::uint32_t> Mesh3D::State::lastId{0};
std::atomic<std::uint32_t> Mesh3D::State::jointBoundsChanges{0};

Mesh3D Mesh3D::create(graphics::Device& device, const MeshData3D& data, const Options& options) {
    data.validate();
    if (data.getVertexCount() > std::numeric_limits<std::uint32_t>::max() || data.getIndexCount() > std::numeric_limits<std::uint32_t>::max()) {
        throw std::invalid_argument("A mesh holds at most 4294967295 vertices and as many indices.");
    }

    auto state = std::make_shared<State>();
    state->id = ++State::lastId;
    state->dynamic = options.dynamic;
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
    std::tie(state->box, state->sphere) = MeshData3D::computeBounds(data.positions);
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

    mesh.packVertices(data, vertices);
    std::vector<std::byte> indexBytes = mesh.packIndices(corners);
    mesh.makeBuffers(device, vertices, indexBytes, options);

    // A dynamic mesh keeps the bytes of its whole vertices to pack its updates into, so no update allocates.
    if (options.dynamic) {
        state->staged = std::move(vertices);
        if (state->indexType == gpu::Device::IndexType::Uint16) {
            state->indexBytes = std::move(indexBytes);
        } else if (state->block) {
            state->placedIndices.reserve(state->indexCount);
        }
    }

    if (options.pickable) {
        state->picking = std::make_unique<MeshPicking3D>(data, std::move(corners), mesh.getSubmeshes());
    }

    mesh.buildDeformation(device, data, options);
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
        state->buffers.push_back(device.createBuffer(bytes, {.usage = {.vertex = true}, .update = update, .label = options.label}));
    }

    state->indexBuffer = device.createBuffer(indices, {.usage = {.index = true}, .update = update, .label = options.label});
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
        state->block->writeContourNormals(device, std::as_bytes(std::span(packed)));
        state->pooledContour = true;
        return;
    }

    state->contourNormals = device.createBuffer(std::as_bytes(std::span(packed)), {.usage = {.vertex = true}, .label = options.label});
}

const graphics::Buffer& Mesh3D::getBarycentrics() const noexcept {
    return state->pooledBarycentrics ? state->block->getBarycentrics() : state->barycentrics;
}

void Mesh3D::buildBarycentrics(graphics::Device& device, const MeshData3D& data, const Options& options) const {
    if (data.barycentrics.empty() || device.leavesOut(Features3D::kWireframes)) {
        return;
    }

    packBarycentrics(data);
    const std::span<const std::byte> bytes = std::as_bytes(std::span(state->stagedBarycentrics));
    if (state->block) {
        state->block->writeBarycentrics(device, 0, bytes);
        state->pooledBarycentrics = true;
    } else {
        const graphics::Buffer::Update update = options.dynamic ? graphics::Buffer::Update::Dynamic : graphics::Buffer::Update::Immutable;
        state->barycentrics = device.createBuffer(bytes, {.usage = {.vertex = true}, .update = update, .label = options.label});
    }

    if (!options.dynamic) {
        state->stagedBarycentrics = {};
    }
}

void Mesh3D::packBarycentrics(const MeshData3D& data) const {
    constexpr float kLargest = std::numeric_limits<std::uint8_t>::max();
    state->stagedBarycentrics.resize(data.barycentrics.size());
    for (std::size_t vertex = 0; vertex < data.barycentrics.size(); ++vertex) {
        const math::Vec3 value = data.barycentrics[vertex];
        const std::array<float, 3> shares{std::clamp(value.x, 0.0F, 1.0F), std::clamp(value.y, 0.0F, 1.0F), std::clamp(value.z, 0.0F, 1.0F)};
        state->stagedBarycentrics[vertex] = {static_cast<std::uint8_t>(std::lround(shares[0] * kLargest)), static_cast<std::uint8_t>(std::lround(shares[1] * kLargest)), static_cast<std::uint8_t>(std::lround(shares[2] * kLargest)), 0};
    }
}

// A shadow volume follows the triangles that the mesh was made with, so a mesh whose vertices move on the GPU or through updates keeps none.
void Mesh3D::buildShadowVolume(graphics::Device& device, const MeshData3D& data, const Options& options) const {
    if (options.dynamic || isSkinned() || hasMorphTargets()) {
        throw std::invalid_argument("A dynamic, skinned or morphed mesh keeps no shadow volume, since its vertices move after it is made. Make it without the option \"shadowVolume\".");
    }

    const ShadowVolume3D::Geometry geometry = ShadowVolume3D::build(data);
    state->shadowVolume = ShadowVolume{
        .vertices = device.createBuffer(std::as_bytes(std::span(geometry.vertices)), {.usage = {.vertex = true}, .label = options.label}),
        .indices = device.createBuffer(std::as_bytes(std::span(geometry.indices)), {.usage = {.index = true}, .label = options.label}),
        .indexCount = static_cast<std::uint32_t>(geometry.indices.size()),
    };
}

bool Mesh3D::isDynamic() const noexcept {
    return state->dynamic;
}

bool Mesh3D::isPickable() const noexcept {
    return state->picking != nullptr;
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
    if (options.skinWeights != nullptr && options.skinWeights->getVertexCount() != count) {
        throw std::invalid_argument(std::format("The skin weights hold {} vertices, while the mesh has {}.", options.skinWeights->getVertexCount(), count));
    }

    if (options.morphTargets != nullptr && options.morphTargets->getVertexCount() != count) {
        throw std::invalid_argument(std::format("The morph targets move a mesh of {} vertices, while the mesh has {}.", options.morphTargets->getVertexCount(), count));
    }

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
    if (packed.rows > capabilities.maxImageSize) {
        throw std::runtime_error(std::format("The skin and the morph targets of the mesh take {} rows of {} texels, past the {} rows of the images of this device. Split the mesh into smaller meshes.", packed.rows, kDeformationWidth, capabilities.maxImageSize));
    }

    const std::span<const std::byte> bytes = std::as_bytes(std::span(packed.texels));
    const std::array<std::span<const std::byte>, 1> levels{bytes};
    state->deformationImage = device.own(device.getGpu().makeImage({.width = kDeformationWidth, .height = packed.rows, .format = gpu::Device::PixelFormat::Rgba32Float, .kind = gpu::Device::ImageKind::Texture, .levels = levels, .label = "haylen-mesh3d-deformation"}));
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

std::uint32_t Mesh3D::getFirstIndex() const noexcept {
    return state->block ? state->block->getFirstIndex() : 0U;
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
    return state->deformationImage.get();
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
    std::swap(state->vertexCount, theirs.vertexCount);
    std::swap(state->indexCount, theirs.indexCount);
    std::swap(state->buffers, theirs.buffers);
    std::swap(state->indexBuffer, theirs.indexBuffer);
    std::swap(state->submeshes, theirs.submeshes);
    std::swap(state->lods, theirs.lods);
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

std::size_t Mesh3D::countBytes() const noexcept {
    std::size_t bytes = state->deformationBytes;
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
    if (!(box.min.isFinite() && box.max.isFinite() && box.min.x <= box.max.x && box.min.y <= box.max.y && box.min.z <= box.max.z)) {
        throw std::invalid_argument("The bounds of a mesh must be a finite box whose largest corner lies on no axis below its smallest corner.");
    }

    const std::array<math::Vec3, 2> corners{box.min, box.max};
    std::tie(state->box, state->sphere) = MeshData3D::computeBounds(corners);
}

const std::optional<Mesh3D::DrawRange>& Mesh3D::getDrawRange() const noexcept {
    return state->drawRange;
}

void Mesh3D::setDrawRange(const std::optional<DrawRange>& value) {
    if (state->streamed) {
        throw std::logic_error("A mesh that streams its levels of detail takes no draw range, since its triangles come and go with its levels. Load the model without the option \"stream\".");
    }

    if (value && (value->firstIndex % 3 != 0 || value->indexCount % 3 != 0 || static_cast<std::size_t>(value->firstIndex) + value->indexCount > state->indexCount)) {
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
    if (static_cast<std::size_t>(firstVertex) + count > state->vertexCount) {
        throw std::invalid_argument(std::format("An update of {} vertices from the vertex {} reaches past the {} vertices of the mesh.", count, firstVertex, state->vertexCount));
    }

    const std::vector<int>& strides = state->vertices.strides;
    state->staged.resize(strides.size());
    for (std::size_t buffer = 0; buffer < state->staged.size(); ++buffer) {
        state->staged[buffer].resize(static_cast<std::size_t>(strides[buffer]) * count);
    }

    if (state->picking) {
        state->picking->updateVertices(data, firstVertex);
    }

    if (state->kept) {
        MeshData3D& kept = changeKeptData().data;
        const auto first = static_cast<std::ptrdiff_t>(firstVertex);
        std::ranges::copy(data.positions, kept.positions.begin() + first);
        std::ranges::copy(data.normals, kept.normals.begin() + first);
        std::ranges::copy(data.tangents, kept.tangents.begin() + first);
        std::ranges::copy(data.uv0, kept.uv0.begin() + first);
        std::ranges::copy(data.uv1, kept.uv1.begin() + first);
        std::ranges::copy(data.colors, kept.colors.begin() + first);
        std::ranges::copy(data.barycentrics, kept.barycentrics.begin() + first);
    }

    packVertices(data, state->staged);
    const std::span<const graphics::Buffer> written = getVertexBuffers();
    const std::size_t first = static_cast<std::size_t>(state->block ? state->block->getFirstVertex() : 0U) + firstVertex;
    for (std::size_t buffer = 0; buffer < state->staged.size(); ++buffer) {
        device.writeBuffer(written[buffer], static_cast<std::size_t>(strides[buffer]) * first, state->staged[buffer]);
    }

    if (barycentrics) {
        packBarycentrics(data);
        const std::span<const std::byte> bytes = std::as_bytes(std::span(state->stagedBarycentrics));
        if (state->block) {
            state->block->writeBarycentrics(device, firstVertex, bytes);
        } else {
            device.writeBuffer(state->barycentrics, static_cast<std::size_t>(firstVertex) * kBarycentricStride, bytes);
        }
    }

    ++state->version;
}

// Indices of 32 bits are whole words, and indices of 16 bits write the words that hold them, from the bytes the mesh keeps.
void Mesh3D::updateIndices(graphics::Device& device, std::span<const std::uint32_t> values, std::uint32_t firstIndex) {
    checkUpdate("indices");
    if (static_cast<std::size_t>(firstIndex) + values.size() > state->indexCount) {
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
    if (state->block) {
        state->placedIndices.resize(values.size());
        std::ranges::transform(values, state->placedIndices.begin(), [base = state->block->getFirstVertex()](std::uint32_t value) { return value + base; });
        const std::size_t first = static_cast<std::size_t>(state->block->getFirstIndex()) + firstIndex;
        device.writeBuffer(state->block->getIndexBuffer(), first * sizeof(std::uint32_t), std::as_bytes(std::span(state->placedIndices)));
        return;
    }

    if (state->indexType == gpu::Device::IndexType::Uint32) {
        device.writeBuffer(state->indexBuffer, static_cast<std::size_t>(firstIndex) * sizeof(std::uint32_t), std::as_bytes(values));
        return;
    }

    for (std::size_t place = 0; place < values.size(); ++place) {
        const auto value = static_cast<std::uint16_t>(values[place]);
        std::memcpy(state->indexBytes.data() + (firstIndex + place) * sizeof(std::uint16_t), &value, sizeof(value));
    }

    const std::size_t begin = static_cast<std::size_t>(firstIndex) * sizeof(std::uint16_t) / 4 * 4;
    const std::size_t end = ((firstIndex + values.size()) * sizeof(std::uint16_t) + 3) / 4 * 4;
    device.writeBuffer(state->indexBuffer, begin, std::span(state->indexBytes).subspan(begin, end - begin));
}

void Mesh3D::packVertices(const MeshData3D& data, std::span<std::vector<std::byte>> buffers) const {
    for (std::size_t vertex = 0; vertex < data.getVertexCount(); ++vertex) {
        for (const Attribute& attribute : state->vertices.attributes) {
            const auto buffer = static_cast<std::size_t>(attribute.buffer);
            std::byte* target = buffers[buffer].data() + vertex * static_cast<std::size_t>(state->vertices.strides[buffer]) + static_cast<std::size_t>(attribute.offset);
            writeValue(data, attribute.semantic, vertex, target);
        }
    }
}

// The indices of a mesh of a pool count from the first vertex of the pool. The bytes of indices of 16 bits round up to whole words of four bytes, which the updates of a dynamic mesh write.
std::vector<std::byte> Mesh3D::packIndices(std::span<const std::uint32_t> values) const {
    if (state->indexType == gpu::Device::IndexType::Uint32) {
        std::vector<std::byte> bytes(values.size_bytes());
        const std::uint32_t base = state->block ? state->block->getFirstVertex() : 0U;
        for (std::size_t place = 0; place < values.size(); ++place) {
            const std::uint32_t value = values[place] + base;
            std::memcpy(bytes.data() + place * sizeof(value), &value, sizeof(value));
        }

        return bytes;
    }

    std::vector<std::byte> bytes((values.size() * sizeof(std::uint16_t) + 3) / 4 * 4);
    for (std::size_t place = 0; place < values.size(); ++place) {
        const auto value = static_cast<std::uint16_t>(values[place]);
        std::memcpy(bytes.data() + place * sizeof(std::uint16_t), &value, sizeof(value));
    }

    return bytes;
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
