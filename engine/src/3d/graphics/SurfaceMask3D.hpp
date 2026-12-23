#pragma once

#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/GpuObject.hpp"

namespace haylen::graphics {
class Device;
} // namespace haylen::graphics

namespace haylen::graphics3d {

// The mask that a view draws some of its mesh instances into through the pass `outline` of the surface contract, at the samples of the view, with a depth that lives for the pass alone, so the nearest of those surfaces wins in each sample. Once the samples resolve, each pixel of the mask holds the share of it that the surfaces cover in red, the share of it that they cover in sight in green and the style of an outline times the first share in blue. A view of two eyes that draws them in one pass of two views keeps a layer of each image for each eye. A view keeps its images while its size, samples, layers and format of depth hold.
class SurfaceMask3D final {
  public:
    static constexpr gpu::Device::PixelFormat kFormat = gpu::Device::PixelFormat::Rgba8;

    void prepare(graphics::Device& device, int viewWidth, int viewHeight, int viewSamples, int viewLayers, gpu::Device::PixelFormat viewDepthFormat);

    // Lets go of the images, once the view draws no such mask.
    void release() noexcept;

    [[nodiscard]] int getSamples() const noexcept {
        return samples;
    }

    // The resolved mask, which the steps after its pass read.
    [[nodiscard]] gpu::Device::Image getImage() const noexcept {
        return mask.get();
    }

    [[nodiscard]] gpu::Device::ColorAttachment getColorAttachment() const noexcept;
    [[nodiscard]] gpu::Device::DepthStencilAttachment getDepthAttachment(float clearDepth) const noexcept;

  private:
    graphics::GpuObject<gpu::Device::Image> mask;
    graphics::GpuObject<gpu::Device::Image> maskSamples;
    graphics::GpuObject<gpu::Device::Image> depth;
    int width = 0;
    int height = 0;
    int samples = 0;
    int layers = 0;
    gpu::Device::PixelFormat depthFormat = gpu::Device::PixelFormat::Depth32Float;
};

} // namespace haylen::graphics3d
