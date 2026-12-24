#pragma once

#include <array>
#include <cstddef>

#include "3d/graphics/VoxelBlocks3D.hpp"
#include "haylen/3d/graphics/ViewEffect3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics {
class Device;
} // namespace haylen::graphics

namespace haylen::graphics3d {

// The images of a volume of voxels with the blocks that change in them. Each level holds the surface closest to each voxel, its normal with its own light, the light that it sends out, and that light in cells of 2, 4 and 8 voxels.
class RadianceVolume3D final {
  public:
    struct Images {
        graphics::GpuObject<gpu::Device::Image> surfaces;
        graphics::GpuObject<gpu::Device::Image> normals;
        graphics::GpuObject<gpu::Device::Image> light;
        graphics::GpuObject<gpu::Device::Image> smaller;
    };

    // The smaller images of the light, one for each of their mip levels.
    static constexpr int kSmallerLevels = 3;

    RadianceVolume3D(graphics::Device& graphics, float voxelSize, int resolution);

    // Whether the device runs the programs of a volume and makes its images.
    [[nodiscard]] static bool canHold(const gpu::Device::Capabilities& capabilities) noexcept;

    [[nodiscard]] VoxelBlocks3D& getBlocks() noexcept {
        return blocks;
    }
    [[nodiscard]] const VoxelBlocks3D& getBlocks() const noexcept {
        return blocks;
    }

    [[nodiscard]] const Images& getImages(int level) const noexcept {
        return images[static_cast<std::size_t>(level)];
    }

    // Whether the whole box around a middle, of a size in meters along the axes of the world, lies in the widest level.
    [[nodiscard]] bool holds(const math::DVec3& middle, const math::Vec3& size) const noexcept;

    // The volume as shaders read it, whose places count from an origin of the world.
    [[nodiscard]] ViewEffect3D::Voxels getVoxels(const math::DVec3& origin) const;
    [[nodiscard]] ViewEffect3D::Voxels::Block makeBlock(const math::DVec3& origin) const noexcept;

  private:
    graphics::Device& device;
    VoxelBlocks3D blocks;
    std::array<Images, VoxelBlocks3D::kLevels> images;
};

} // namespace haylen::graphics3d
