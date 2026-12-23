#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Buffer.hpp"
#include "haylen/graphics/GpuObject.hpp"

namespace haylen::graphics {
class Device;
class FrameComposer;
} // namespace haylen::graphics

namespace haylen::graphics3d {

// The depth of the occluders of a view in the frame that draws it, in an image of the size of the view, and the pyramid of the farthest depths of its pixels in a storage buffer, whose first level holds a number for each four by four pixels and each later level one for each four by four numbers of the level before, until both sides of a level hold at most four. The program `culling3d_occlusion` asks the level where the box of a copy spans a few numbers, so a test costs the same at every size. The pyramid holds no depth of an earlier frame, so a camera that jumps hides nothing that shows.
class DepthPyramid3D final {
  public:
    // The pipelines of the programs `culling3d_first_level` and `culling3d_level`.
    struct Pipelines {
        gpu::Device::Pipeline first{};
        gpu::Device::Pipeline later{};
    };

    // How many levels the pyramid of a view of the size has.
    [[nodiscard]] static int countLevels(int width, int height) noexcept;

    // Makes the image and the buffers for a view of the size, unless it holds them, whose depth is the farthest at 0 when it is reversed and at 1 otherwise.
    void prepare(graphics::Device& device, int width, int height, gpu::Device::PixelFormat format, bool reversed);

    // Builds every level from the depth that the last pass into the image left, in a compute pass of the frame.
    void build(graphics::Device& device, graphics::FrameComposer& composer, const Pipelines& pipelines) const;

    [[nodiscard]] gpu::Device::Image getImage() const noexcept {
        return image.get();
    }
    [[nodiscard]] const graphics::Buffer& getLevels() const noexcept {
        return levels;
    }

  private:
    // The uniform block of the programs, laid out under the std140 rules: the size of the level that a level reads with the first of its numbers, and the size of the level with the first of its numbers and 1 for reversed depth.
    struct LevelBlock {
        std::array<std::int32_t, 4> source{};
        std::array<std::int32_t, 4> target{};
    };

    // The pixels or numbers along each side that one number of a level gathers, the most numbers along a side of the last level, the invocations along each side of a workgroup, and the slots of the block, the pyramid and the image.
    static constexpr int kStep = 4;
    static constexpr int kLastSide = 4;
    static constexpr int kWorkgroupSide = 8;
    static constexpr std::size_t kParamsBlock = 0;
    static constexpr std::size_t kLevelsStorage = 0;
    static constexpr std::size_t kDepthSlot = 0;

    [[nodiscard]] static int divide(int value, int size) noexcept;

    graphics::GpuObject<gpu::Device::Image> image;
    graphics::Buffer levels;
    graphics::Buffer params;
    int width = 0;
    int height = 0;
};

} // namespace haylen::graphics3d
