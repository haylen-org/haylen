#include "3d/graphics/Deformations3D.hpp"

#include <algorithm>
#include <array>
#include <format>
#include <limits>
#include <stdexcept>
#include <utility>

#include "3d/graphics/MeshDeformation3D.hpp"
#include "haylen/3d/animation/Skin3D.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/DualQuat.hpp"

namespace haylen::graphics3d {

std::size_t Deformations3D::update(graphics::Device& device, graphics::FrameComposer& composer, const RenderWorld3D& world, bool preskins) {
    const RenderWorld3D::Instances instances = world.getInstances();
    const std::span<const std::uint32_t> places = world.getDeformed();
    const int maxRows = device.getGpu().getCapabilities().maxTextureSize;
    changed = false;
    moved = false;
    dirtyFirst = std::numeric_limits<int>::max();
    dirtyEnd = 0;
    if (needsLayout(instances, places)) {
        lay(device, instances, places, maxRows, preskins);
        changed = true;
        moved = true;
    }

    // An instance whose palette or weights changed shows its other block, which takes them, and reads the block it showed for the frame before, unless it teleported. Its directory changes then and in the next frame, which reads the block it shows for both. A new layout names no directory at the places that no deformed instance holds.
    if (moved) {
        directories.assign(world.size(), 0);
    } else {
        directories.resize(world.size());
    }
    for (const std::uint32_t place : places) {
        Entry& entry = entries[instances.slots[place]];
        const Mesh3D& mesh = instances.meshes[place];
        const bool keepsMotion = mesh.getDeformation().keepsMotion;
        bool turned = false;
        if (keepsMotion) {
            turned = mesh.hasMotion() && instances.teleported[place] == 0;
        } else if (entry.version != instances.deformVersions[place]) {
            entry.shown = 1 - entry.shown;
            entry.version = instances.deformVersions[place];
            entry.dualQuaternions[static_cast<std::size_t>(entry.shown)] = instances.dualQuaternions[place] != 0;
            const int block = entry.first + kDirectoryTexels + entry.shown * entry.texels;
            writeBlock(texels, instances, place, block);
            markRows(block, entry.texels);
            turned = instances.teleported[place] == 0;
            changed = true;
        }

        const std::span<float> directory = std::span(texels).subspan(static_cast<std::size_t>(entry.first) * 4, 4);
        const std::array<float, 4> kept{directory[0], directory[1], directory[2], directory[3]};
        writeDirectory(directory, entry, static_cast<int>(mesh.getDeformation().jointCount), turned);
        if (!std::ranges::equal(kept, directory)) {
            markRows(entry.first, 1);
            changed = changed || keepsMotion;
        }

        directories[place] = entry.first;
    }

    if (preskins) {
        listBends(device, instances, places);
    }

    prepareImage(device, maxRows);
    if (dirtyEnd <= dirtyFirst) {
        return 0;
    }

    const int width = Mesh3D::kDeformationWidth;
    const int firstRow = dirtyFirst / width;
    const int endRow = (dirtyEnd + width - 1) / width;
    const std::span<const float> rows = std::span<const float>(texels).subspan(static_cast<std::size_t>(firstRow) * width * 4, static_cast<std::size_t>(endRow - firstRow) * width * 4);
    composer.addImageWrite({.image = image.get(), .region = {0, firstRow, width, endRow - firstRow}, .pixels = std::as_bytes(rows)});
    return rows.size_bytes();
}

// A block holds the three rows of the matrix of each joint and then the weights, four to a texel, and that of a mesh that keeps its motion the one weight of its target.
int Deformations3D::getBlockTexels(const Mesh3D& mesh) noexcept {
    const Mesh3D::Deformation& deformation = mesh.getDeformation();
    if (deformation.keepsMotion) {
        return 1;
    }

    return static_cast<int>(deformation.jointCount * 3 + (deformation.morphTargetCount + 3) / 4);
}

// The vertices of a mesh that keeps its motion stand where its buffers say in this frame, so no compute program bends them for its shadows.
std::uint32_t Deformations3D::countBentVertices(const Mesh3D& mesh) noexcept {
    return mesh.getDeformation().keepsMotion ? 0U : mesh.getVertexCount();
}

// The version of the vertices that the bent positions follow, which a mesh without bent positions never changes.
std::uint32_t Deformations3D::getShape(const Mesh3D& mesh) noexcept {
    return mesh.getDeformation().keepsMotion ? 0U : mesh.getVersion();
}

// The blocks move when a deformed instance arrives, leaves or takes a mesh of another size of block or of other vertices, such as a mesh whose level of detail arrived, and when one deforms again after a layout left it out.
bool Deformations3D::needsLayout(const RenderWorld3D::Instances& instances, std::span<const std::uint32_t> places) const noexcept {
    if (places.size() != laidCount) {
        return true;
    }

    for (const std::uint32_t place : places) {
        const std::uint32_t slot = instances.slots[place];
        if (slot >= entries.size()) {
            return true;
        }

        const Entry& entry = entries[slot];
        const Mesh3D& mesh = instances.meshes[place];
        if (entry.layout != layout || entry.generation != instances.generations[slot] || entry.texels != getBlockTexels(mesh) || entry.vertexCount != countBentVertices(mesh) || entry.meshVersion != getShape(mesh)) {
            return true;
        }
    }

    return false;
}

// Lays the directory and the blocks of every deformed instance one after the other, in the order of the deformed places, and the bent positions of their vertices in the same order. An instance that the image held keeps both of its blocks, so its motion stays, and a new one shows its palette and weights in both. The positions move with the layout, so every instance is bent again.
void Deformations3D::lay(graphics::Device& device, const RenderWorld3D::Instances& instances, std::span<const std::uint32_t> places, int maxRows, bool preskins) {
    std::size_t total = 0;
    for (const std::uint32_t place : places) {
        total += kDirectoryTexels + static_cast<std::size_t>(getBlockTexels(instances.meshes[place])) * 2;
    }

    const auto width = static_cast<std::size_t>(Mesh3D::kDeformationWidth);
    const std::size_t rows = (total + width - 1) / width;
    if (rows > static_cast<std::size_t>(maxRows)) {
        throw std::runtime_error(std::format("The palettes and the morph weights of the skinned and morphed instances of a 3D world take {} rows of {} texels, past the {} rows of the images of this device. Draw fewer of them in one world, or give their meshes fewer joints and morph targets.", rows, width, maxRows));
    }

    const std::uint32_t held = layout++;
    entries.resize(std::max(entries.size(), instances.generations.size()));
    laid.assign(rows * width * 4, 0.0F);
    int cursor = 0;
    std::uint32_t vertices = 0;
    for (const std::uint32_t place : places) {
        const std::uint32_t slot = instances.slots[place];
        const Mesh3D& mesh = instances.meshes[place];
        const int blockTexels = getBlockTexels(mesh);
        Entry& entry = entries[slot];
        if (mesh.getDeformation().keepsMotion) {
            entry = {.generation = instances.generations[slot], .texels = blockTexels};
            laid[static_cast<std::size_t>(cursor + kDirectoryTexels + blockTexels) * 4] = 1.0F;
        } else if (entry.layout == held && entry.generation == instances.generations[slot] && entry.texels == blockTexels) {
            const auto from = texels.begin() + static_cast<std::ptrdiff_t>(entry.first + kDirectoryTexels) * 4;
            std::copy(from, from + static_cast<std::ptrdiff_t>(blockTexels) * 8, laid.begin() + static_cast<std::ptrdiff_t>(cursor + kDirectoryTexels) * 4);
        } else {
            const bool dual = instances.dualQuaternions[place] != 0;
            entry = {.generation = instances.generations[slot], .texels = blockTexels, .version = instances.deformVersions[place], .dualQuaternions = {dual, dual}};
            writeBlock(laid, instances, place, cursor + kDirectoryTexels);
            writeBlock(laid, instances, place, cursor + kDirectoryTexels + blockTexels);
        }

        entry.layout = layout;
        entry.first = cursor;
        entry.firstVertex = vertices;
        entry.vertexCount = countBentVertices(mesh);
        entry.meshVersion = getShape(mesh);
        entry.bent.reset();
        const std::span<float> placed = std::span(laid).subspan(static_cast<std::size_t>(cursor + 1) * 4, 4);
        placed[0] = static_cast<float>(entry.firstVertex);
        placed[1] = static_cast<float>(entry.vertexCount);
        cursor += kDirectoryTexels + blockTexels * 2;
        vertices += entry.vertexCount;
    }

    std::swap(texels, laid);
    laidCount = places.size();
    markRows(0, cursor);
    if (preskins) {
        preparePositions(device, vertices);
    }
}

// The storage buffer of bent positions grows to twice its vertices while the deformed instances outgrow it. The second directory texel names the first vertex of an instance as a float, which holds every whole number up to 2 to the power of 24 exactly.
void Deformations3D::preparePositions(graphics::Device& device, std::size_t vertices) {
    constexpr std::size_t kMaxVertices = std::size_t{1} << 24U;
    constexpr std::size_t kVertexBytes = 3 * sizeof(float);
    const std::size_t maxBytes = device.getGpu().getCapabilities().maxStorageBufferSize;
    if (vertices > kMaxVertices || vertices * kVertexBytes > maxBytes) {
        throw std::runtime_error(std::format("The skinned and morphed instances of a 3D world hold {} vertices, past the {} that this device bends for their shadows. Draw fewer of them in one world, or give their meshes fewer vertices.", vertices, std::min(kMaxVertices, maxBytes / kVertexBytes)));
    }

    if (positions.isValid() && vertices <= positionsCapacity) {
        return;
    }

    positionsCapacity = std::min(std::max(vertices, positionsCapacity * 2), std::min(kMaxVertices, maxBytes / kVertexBytes));
    positions = device.createBuffer(std::max<std::size_t>(positionsCapacity, 1) * kVertexBytes, {.usage = {.storage = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "haylen-preskin3d-positions", .announcesLoss = false});
}

// An instance that casts shadows is bent once its palette or its weights changed since a compute pass made its bent positions, or once the layout moved them. Each bend reads its directory from a uniform block of its own, at the alignment of uniform buffers.
void Deformations3D::listBends(graphics::Device& device, const RenderWorld3D::Instances& instances, std::span<const std::uint32_t> places) {
    const int maxGroups = device.getGpu().getCapabilities().maxWorkgroupCount;
    bends.clear();
    for (const std::uint32_t place : places) {
        const std::uint32_t slot = instances.slots[place];
        const Entry& entry = entries[slot];
        if (instances.castsShadows[place] == 0 || entry.vertexCount == 0 || entry.bent == entry.version) {
            continue;
        }

        const int groups = static_cast<int>((entry.vertexCount + kWorkgroupSize - 1) / kWorkgroupSize);
        if (groups > maxGroups) {
            throw std::runtime_error(std::format("A skinned or morphed 3D mesh of {} vertices casts shadows, while this device bends at most {} vertices of a mesh for its shadows. Split the mesh into smaller meshes.", entry.vertexCount, static_cast<std::size_t>(maxGroups) * kWorkgroupSize));
        }

        bends.push_back({.slot = slot, .version = entry.version, .directory = entry.first, .groups = groups, .mesh = instances.meshes[place].getDeformationImage()});
    }

    if (bends.empty()) {
        return;
    }

    constexpr std::size_t kStride = gpu::Device::kUniformBufferAlignment / sizeof(std::int32_t);
    paramWords.assign(bends.size() * kStride, 0);
    for (std::size_t index = 0; index < bends.size(); ++index) {
        paramWords[index * kStride] = bends[index].directory;
    }

    const std::span<const std::byte> bytes = std::as_bytes(std::span(paramWords));
    if (!params.isValid() || params.getSize() < bytes.size()) {
        params = device.createBuffer(std::max(bytes.size(), params.isValid() ? params.getSize() * 2 : 0), {.usage = {.uniform = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "haylen-preskin3d-params", .announcesLoss = false});
    }

    device.writeBuffer(params, 0, bytes);
}

void Deformations3D::preskin(graphics::Device& device, graphics::FrameComposer& composer, gpu::Device::Pipeline pipeline) {
    if (bends.empty()) {
        return;
    }

    gpu::Device& gpu = device.getGpu();
    gpu::Device::ComputeBindings bindings;
    bindings.storageBuffers[kBentStorage] = positions.getGpuBuffer();
    bindings.textures[kWorldSlot] = image.get();
    bindings.samplers[kSamplerSlot] = device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    composer.beginComputePass("haylen-preskin3d");
    gpu.applyComputePipeline(pipeline);
    for (std::size_t index = 0; index < bends.size(); ++index) {
        bindings.uniformBuffers[kParamsBlock] = {.buffer = params.getGpuBuffer(), .offset = index * gpu::Device::kUniformBufferAlignment};
        bindings.textures[kMeshSlot] = bends[index].mesh;
        gpu.applyComputeBindings(bindings);
        gpu.dispatch(bends[index].groups, 1, 1);
        entries[bends[index].slot].bent = bends[index].version;
    }

    composer.endComputePass();
    bends.clear();
}

void Deformations3D::writeBlock(std::span<float> values, const RenderWorld3D::Instances& instances, std::uint32_t place, int first) noexcept {
    const std::vector<float>& palette = instances.palettes[place];
    const std::vector<float>& weights = instances.morphWeights[place];
    const auto start = values.begin() + static_cast<std::ptrdiff_t>(first) * 4;
    std::ranges::copy(palette, start);
    std::ranges::copy(weights, start + static_cast<std::ptrdiff_t>(palette.size()));
    if (instances.dualQuaternions[place] != 0) {
        writeDualQuaternions(values.subspan(static_cast<std::size_t>(first) * 4, palette.size()));
    }
}

// The world keeps the matrices of a palette of dual quaternions clear of axes of length zero, so every rotation exists.
void Deformations3D::writeDualQuaternions(std::span<float> rows) noexcept {
    for (std::size_t joint = 0; joint < rows.size() / animation3d::Skin3D::kRowFloats; ++joint) {
        const std::span<float, animation3d::Skin3D::kRowFloats> row = rows.subspan(joint * animation3d::Skin3D::kRowFloats).first<animation3d::Skin3D::kRowFloats>();
        const math::DualQuat bend = MeshDeformation3D::readTurn(row);
        const std::array<float, animation3d::Skin3D::kRowFloats> written{bend.real.x, bend.real.y, bend.real.z, bend.real.w, bend.dual.x, bend.dual.y, bend.dual.z, bend.dual.w, 0.0F, 0.0F, 0.0F, 0.0F};
        std::ranges::copy(written, row.begin());
    }
}

// The first directory texel holds the first texels of the palette of this frame and of the frame before, and of the weights of both, which follow the palettes.
void Deformations3D::writeDirectory(std::span<float> values, const Entry& entry, int joints, bool turned) noexcept {
    const int beforeBlock = turned ? 1 - entry.shown : entry.shown;
    const int shown = entry.first + kDirectoryTexels + entry.shown * entry.texels;
    const int before = entry.first + kDirectoryTexels + beforeBlock * entry.texels;
    values[0] = static_cast<float>(entry.dualQuaternions[static_cast<std::size_t>(entry.shown)] ? -shown : shown);
    values[1] = static_cast<float>(entry.dualQuaternions[static_cast<std::size_t>(beforeBlock)] ? -before : before);
    values[2] = static_cast<float>(shown + joints * 3);
    values[3] = static_cast<float>(before + joints * 3);
}

// The image grows to twice its rows while the blocks outgrow it, up to the rows of the images of the device, and a new image takes every row of the copy.
void Deformations3D::prepareImage(graphics::Device& device, int maxRows) {
    const int rows = static_cast<int>(texels.size() / (static_cast<std::size_t>(Mesh3D::kDeformationWidth) * 4));
    if (rows == 0 || (image.isValid() && rows <= imageRows)) {
        return;
    }

    imageRows = std::max(rows, std::min(imageRows * 2, maxRows));
    image = device.makeImage({.width = Mesh3D::kDeformationWidth, .height = imageRows, .format = gpu::Device::PixelFormat::Rgba32Float, .kind = gpu::Device::ImageKind::Dynamic, .label = "haylen-deformations3d"});
    markRows(0, rows * Mesh3D::kDeformationWidth);
}

void Deformations3D::markRows(int first, int count) noexcept {
    dirtyFirst = std::min(dirtyFirst, first);
    dirtyEnd = std::max(dirtyEnd, first + count);
}

} // namespace haylen::graphics3d
