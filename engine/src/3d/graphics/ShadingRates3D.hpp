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

// The shading rates of the tiles of a view, which the program `shadingrate3d` measures in every frame from the light that the view drew in the frame before and the motion of its surfaces, in an image that the pass of the surfaces shades by.
class ShadingRates3D final {
  public:
    // What the rates of a frame follow: the size of the view in pixels, the largest share of the light between two neighbors that one shading over both may lose, the exposure of the view, the count of the frames that the slot of the view drew and that of the frames in a row that drew the same picture.
    struct Frame {
        int width = 0;
        int height = 0;
        float contrast = 0.0F;
        float exposure = 1.0F;
        std::uint64_t number = 0;
        std::uint64_t stillFrames = 0;
    };

    // The images that the program reads: the light without exposure and the motion in pixels, both of the size of the view.
    struct Images {
        gpu::Device::Image previousLight{};
        gpu::Device::Image motion{};
    };

    // The bytes that `write` sends in a frame.
    static constexpr std::size_t kBlockSize = 48;

    // Whether the device shades the tiles of a pass at the rates of an image and measures them in a compute program.
    [[nodiscard]] static bool runs(const gpu::Device::Capabilities& capabilities) noexcept;

    // Makes the image and the buffers for a view of the size, unless it holds them.
    void prepare(graphics::Device& device, int viewWidth, int viewHeight);

    // Writes the block of the frame, before the passes that read it.
    void write(graphics::Device& device, const Frame& frame) const;

    // Measures the rate of every tile in a compute pass and copies the rates into the image.
    void measure(graphics::Device& device, graphics::FrameComposer& composer, gpu::Device::Pipeline pipeline, const Images& images) const;

    [[nodiscard]] gpu::Device::Image getImage() const noexcept {
        return image.get();
    }

  private:
    // The uniform block of the program, laid out under the std140 rules as `shadingrate3d_params` of `shadingrate3d.glsl` declares it.
    struct Block {
        std::array<std::int32_t, 4> view{};
        std::array<std::int32_t, 4> tiles{};
        std::array<float, 4> settings{};
    };

    static_assert(sizeof(Block) == kBlockSize);

    // The frames in which every tile shades once at the whole rate, as the program counts them, the tiles in each word of the buffer, the invocations along each side of a workgroup, and the slots of the block, the rates and the images.
    static constexpr std::uint64_t kTurn = 16;
    static constexpr int kWordTiles = 4;
    static constexpr int kWorkgroupSide = 8;
    static constexpr std::size_t kParamsBlock = 0;
    static constexpr std::size_t kRatesStorage = 0;
    static constexpr std::size_t kLightSlot = 0;
    static constexpr std::size_t kMotionSlot = 1;

    [[nodiscard]] static int divide(int value, int size) noexcept;

    graphics::GpuObject<gpu::Device::Image> image;
    graphics::Buffer rates;
    graphics::Buffer params;
    int width = 0;
    int height = 0;
    int columns = 0;
    int rows = 0;
};

} // namespace haylen::graphics3d
