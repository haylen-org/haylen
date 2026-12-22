#include "3d/graphics/Deformations3D.hpp"

#include <algorithm>
#include <array>
#include <format>
#include <limits>
#include <stdexcept>
#include <utility>

#include "haylen/3d/animation/Skin3D.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/math/DualQuat.hpp"
#include "haylen/math/Mat3.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

std::size_t Deformations3D::update(graphics::Device& device, graphics::FrameComposer& composer, const RenderWorld3D& world) {
    const RenderWorld3D::Instances instances = world.getInstances();
    const std::span<const std::uint32_t> places = world.getDeformed();
    const int maxRows = device.getGpu().getCapabilities().maxImageSize;
    changed = false;
    moved = false;
    dirtyFirst = std::numeric_limits<int>::max();
    dirtyEnd = 0;
    if (needsLayout(instances, places)) {
        lay(instances, places, maxRows);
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
        bool turned = false;
        if (entry.version != instances.deformVersions[place]) {
            entry.shown = 1 - entry.shown;
            entry.version = instances.deformVersions[place];
            entry.dualQuaternions[entry.shown] = instances.dualQuaternions[place] != 0;
            const int block = entry.first + 1 + entry.shown * entry.texels;
            writeBlock(texels, instances, place, block);
            markRows(block, entry.texels);
            turned = instances.teleported[place] == 0;
            changed = true;
        }

        const std::span<float> directory = std::span(texels).subspan(static_cast<std::size_t>(entry.first) * 4, 4);
        const std::array<float, 4> kept{directory[0], directory[1], directory[2], directory[3]};
        writeDirectory(directory, entry, static_cast<int>(instances.meshes[place].getDeformation().jointCount), turned);
        if (!std::ranges::equal(kept, directory)) {
            markRows(entry.first, 1);
        }

        directories[place] = entry.first;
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

// A block holds the three rows of the matrix of each joint and then the weights, four to a texel.
int Deformations3D::getBlockTexels(const Mesh3D& mesh) noexcept {
    const Mesh3D::Deformation& deformation = mesh.getDeformation();
    return static_cast<int>(deformation.jointCount * 3 + (deformation.morphTargetCount + 3) / 4);
}

// The blocks move when a deformed instance arrives, leaves or takes a mesh of another size of block.
bool Deformations3D::needsLayout(const RenderWorld3D::Instances& instances, std::span<const std::uint32_t> places) const noexcept {
    if (places.size() != laidCount) {
        return true;
    }

    for (const std::uint32_t place : places) {
        const std::uint32_t slot = instances.slots[place];
        if (slot >= entries.size() || entries[slot].generation != instances.generations[slot] || entries[slot].texels != getBlockTexels(instances.meshes[place])) {
            return true;
        }
    }

    return false;
}

// Lays the directory and the blocks of every deformed instance one after the other, in the order of the deformed places. An instance that the image held keeps both of its blocks, so its motion stays, and a new one shows its palette and weights in both.
void Deformations3D::lay(const RenderWorld3D::Instances& instances, std::span<const std::uint32_t> places, int maxRows) {
    std::size_t total = 0;
    for (const std::uint32_t place : places) {
        total += 1 + static_cast<std::size_t>(getBlockTexels(instances.meshes[place])) * 2;
    }

    const auto width = static_cast<std::size_t>(Mesh3D::kDeformationWidth);
    const std::size_t rows = (total + width - 1) / width;
    if (rows > static_cast<std::size_t>(maxRows)) {
        throw std::runtime_error(std::format("The palettes and the morph weights of the skinned and morphed instances of a 3D world take {} rows of {} texels, past the {} rows of the images of this device. Draw fewer of them in one world, or give their meshes fewer joints and morph targets.", rows, width, maxRows));
    }

    entries.resize(std::max(entries.size(), instances.generations.size()));
    laid.assign(rows * width * 4, 0.0F);
    int cursor = 0;
    for (const std::uint32_t place : places) {
        const std::uint32_t slot = instances.slots[place];
        const int blockTexels = getBlockTexels(instances.meshes[place]);
        Entry& entry = entries[slot];
        if (entry.generation == instances.generations[slot] && entry.texels == blockTexels) {
            const auto from = texels.begin() + static_cast<std::ptrdiff_t>(entry.first + 1) * 4;
            std::copy(from, from + static_cast<std::ptrdiff_t>(blockTexels) * 8, laid.begin() + static_cast<std::ptrdiff_t>(cursor + 1) * 4);
        } else {
            const bool dual = instances.dualQuaternions[place] != 0;
            entry = {.generation = instances.generations[slot], .texels = blockTexels, .version = instances.deformVersions[place], .dualQuaternions = {dual, dual}};
            writeBlock(laid, instances, place, cursor + 1);
            writeBlock(laid, instances, place, cursor + 1 + blockTexels);
        }

        entry.first = cursor;
        cursor += 1 + blockTexels * 2;
    }

    std::swap(texels, laid);
    laidCount = places.size();
    markRows(0, cursor);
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
        float* row = rows.data() + joint * animation3d::Skin3D::kRowFloats;
        const math::Vec3 x{row[0], row[4], row[8]};
        const math::Vec3 y{row[1], row[5], row[9]};
        const math::Vec3 z{row[2], row[6], row[10]};
        const math::Mat3 axes = math::Mat3::fromColumns(x * (1.0F / x.getLength()), y * (1.0F / y.getLength()), z * (1.0F / z.getLength()));
        const math::Quat rotation = math::Quat::fromMatrix(axes);
        const math::DualQuat bend = math::DualQuat::fromRotationTranslation(rotation, {row[3], row[7], row[11]});
        const std::array<float, animation3d::Skin3D::kRowFloats> written{bend.real.x, bend.real.y, bend.real.z, bend.real.w, bend.dual.x, bend.dual.y, bend.dual.z, bend.dual.w, 0.0F, 0.0F, 0.0F, 0.0F};
        std::ranges::copy(written, row);
    }
}

// The directory holds the first texels of the palette of this frame and of the frame before, and of the weights of both, which follow the palettes.
void Deformations3D::writeDirectory(std::span<float> values, const Entry& entry, int joints, bool turned) noexcept {
    const int beforeBlock = turned ? 1 - entry.shown : entry.shown;
    const int shown = entry.first + 1 + entry.shown * entry.texels;
    const int before = entry.first + 1 + beforeBlock * entry.texels;
    values[0] = static_cast<float>(entry.dualQuaternions[entry.shown] ? -shown : shown);
    values[1] = static_cast<float>(entry.dualQuaternions[beforeBlock] ? -before : before);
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
    image = device.own(device.getGpu().makeImage({.width = Mesh3D::kDeformationWidth, .height = imageRows, .format = gpu::Device::PixelFormat::Rgba32Float, .kind = gpu::Device::ImageKind::Dynamic, .label = "haylen-deformations3d"}));
    markRows(0, rows * Mesh3D::kDeformationWidth);
}

void Deformations3D::markRows(int first, int count) noexcept {
    dirtyFirst = std::min(dirtyFirst, first);
    dirtyEnd = std::max(dirtyEnd, first + count);
}

} // namespace haylen::graphics3d
