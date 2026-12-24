#include "3d/graphics/RadianceVolume3D.hpp"

#include <cmath>
#include <cstdint>
#include <string_view>

#include "3d/graphics/TraceScene3D.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Texture.hpp"

namespace haylen::graphics3d {

RadianceVolume3D::RadianceVolume3D(graphics::Device& graphics, float voxelSize, int resolution) : device(graphics), blocks(voxelSize, resolution) {
    using Format = gpu::Device::PixelFormat;
    const std::array<int, 3>& counts = blocks.getCounts();
    // clang-format off
    const auto make = [&](int side, Format format, std::string_view label) {
        return device.makeImage({.type = gpu::Device::TextureType::Volume, .width = counts[0] * side, .height = counts[1] * side, .layers = counts[2] * side, .format = format, .kind = gpu::Device::ImageKind::Storage, .label = label});
    };
    // clang-format on
    for (Images& level : images) {
        level.surfaces = make(VoxelBlocks3D::kSide, Format::Rgba8, "haylen-voxels3d-surfaces");
        level.normals = make(VoxelBlocks3D::kSide, Format::Rgba8, "haylen-voxels3d-normals");
        level.layers = make(VoxelBlocks3D::kSide, Format::Rgba8, "haylen-voxels3d-layers");
        level.light = make(VoxelBlocks3D::kSide, Format::Rgba16Float, "haylen-voxels3d-light");
        level.half = make(VoxelBlocks3D::kSide / 2, Format::Rgba16Float, "haylen-voxels3d-half");
    }
}

bool RadianceVolume3D::canHold(const gpu::Device::Capabilities& capabilities) noexcept {
    const gpu::Device::FormatSupport& light = capabilities.getFormat(gpu::Device::PixelFormat::Rgba16Float);
    const gpu::Device::FormatSupport& surfaces = capabilities.getFormat(gpu::Device::PixelFormat::Rgba8);
    return TraceScene3D::canTrace(capabilities) && light.storage && light.filter && surfaces.storage;
}

bool RadianceVolume3D::holds(const math::DVec3& middle, const math::Vec3& size) const noexcept {
    constexpr int kWidest = VoxelBlocks3D::kLevels - 1;
    const VoxelBlocks3D::Range& held = blocks.getHeld(kWidest);
    const double side = blocks.getBlockSize(kWidest);
    const std::array<double, 3> center{middle.x, middle.y, middle.z};
    const std::array<float, 3> widths{size.x, size.y, size.z};
    for (std::size_t axis = 0; axis < center.size(); ++axis) {
        const double half = static_cast<double>(widths[axis]) * 0.5;
        if (center[axis] - half < static_cast<double>(held.first[axis]) * side || center[axis] + half > static_cast<double>(held.end[axis]) * side) {
            return false;
        }
    }

    return true;
}

ViewEffect3D::Voxels RadianceVolume3D::getVoxels(const math::DVec3& origin) const {
    constexpr auto kRepeat = graphics::Texture::Wrap::Repeat;
    constexpr auto kLinear = graphics::Texture::Filter::Linear;
    ViewEffect3D::Voxels voxels{.sampler = device.getSampler({.filter = kLinear, .wrapU = kRepeat, .wrapV = kRepeat, .wrapW = kRepeat}), .block = makeBlock(origin)};
    for (std::size_t level = 0; level < images.size(); ++level) {
        voxels.light[level] = images[level].light.get();
        voxels.surfaces[level] = images[level].surfaces.get();
        voxels.normals[level] = images[level].normals.get();
    }

    return voxels;
}

// The images repeat, so the place of the origin in them stays small however far it lies from the zero of the world.
ViewEffect3D::Voxels::Block RadianceVolume3D::makeBlock(const math::DVec3& origin) const noexcept {
    const std::array<double, 3> from{origin.x, origin.y, origin.z};
    const std::array<int, 3>& counts = blocks.getCounts();
    ViewEffect3D::Voxels::Block block{.counts = {static_cast<float>(counts[0] * VoxelBlocks3D::kSide), static_cast<float>(counts[1] * VoxelBlocks3D::kSide), static_cast<float>(counts[2] * VoxelBlocks3D::kSide), static_cast<float>(VoxelBlocks3D::kLevels)}};
    for (int index = 0; index < VoxelBlocks3D::kLevels; ++index) {
        const auto level = static_cast<std::size_t>(index);
        const VoxelBlocks3D::Range& held = blocks.getHeld(index);
        const double voxel = blocks.getVoxelSize(index);
        const double side = blocks.getBlockSize(index);
        for (std::size_t axis = 0; axis < 3; ++axis) {
            const double width = side * counts[axis];
            const double inside = from[axis] - std::floor(from[axis] / width) * width;
            block.places[level][axis] = static_cast<float>(inside / voxel);
            block.lowest[level][axis] = static_cast<float>(static_cast<double>(held.first[axis]) * side - from[axis]);
            block.highest[level][axis] = static_cast<float>(static_cast<double>(held.end[axis]) * side - from[axis]);
        }

        block.places[level][3] = static_cast<float>(1.0 / voxel);
        block.lowest[level][3] = static_cast<float>(voxel);
    }

    return block;
}

} // namespace haylen::graphics3d
