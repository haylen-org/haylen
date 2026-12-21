#pragma once

#include <webgpu/webgpu.h>

#include <memory>
#include <string>

#include "gpu/webgpu/ScaledDrawable.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/gpu/Surface.hpp"

namespace haylen::gpu::webgpu {

// The canvas of the page that the frames are drawn into, configured for the device in the format the browser prefers for every canvas, with the depth and stencil attachment of the frames and the multisampled color attachment that resolves into the canvas when the window asks for more than one sample. The browser presents the texture of the canvas when the frame returns to its event loop, at the pace of the display, so frames never run without vertical sync. The drawing buffer of the canvas takes the size of the window, and a smaller drawable draws into a texture of its own that the frame scales over the canvas.
class Swapchain final {
  public:
    static constexpr Device::PixelFormat kDepthFormat = Device::PixelFormat::Depth24Stencil8;

    // The canvas of the surface draws in the format and with the samples of the swapchain pipelines of the device. A canvas of half floats asks the browser for the extended tone mapping, which shows the light above the white of standard content on a display of high dynamic range, a canvas of eight bits that asks for Display P3 asks the browser for that color space, and the canvas configures itself at once, so the device knows whether the browser took them.
    Swapchain(WGPUInstance instance, WGPUDevice owner, const Surface& target, Device::PixelFormat canvasFormat, int samples, bool displayP3);
    Swapchain(const Swapchain&) = delete;
    Swapchain& operator=(const Swapchain&) = delete;
    ~Swapchain();

    // The format that the browser prefers for every canvas of the page, `Rgba8` or `Bgra8`, which the page composites without a conversion.
    [[nodiscard]] static Device::PixelFormat getPreferredFormat();

    // Takes the new size of the drawable and of the canvas in pixels, which the next frame configures.
    void resize(const Surface::Size& value) noexcept;

    // Takes another sample count, whose attachments the next frame makes.
    void setSampleCount(int value) noexcept;

    // Takes the texture of the canvas for the frame, once per frame, and returns whether the frame has one, which a canvas without pixels lacks.
    [[nodiscard]] bool acquire();

    // Records the scale of a smaller drawable over the canvas of a frame that drew into it, before the frame is submitted.
    void recordScale(WGPUCommandEncoder encoder) const;

    // Lets go of the texture of the frame once the frame is submitted.
    void release() noexcept;

    [[nodiscard]] WGPUTextureView getColorView() const noexcept;
    [[nodiscard]] WGPUTextureView getResolveView() const noexcept;
    [[nodiscard]] WGPUTextureView getDepthView() const noexcept;
    [[nodiscard]] Device::PixelFormat getFormat() const noexcept;
    [[nodiscard]] int getSampleCount() const noexcept;

    // Whether the browser shows the canvas in extended range, which it tells once the canvas is configured.
    [[nodiscard]] bool isExtended() const noexcept {
        return extended;
    }

    // Whether the browser shows the canvas of eight bits in the colors of Display P3, which it tells once the canvas is configured.
    [[nodiscard]] bool showsDisplayP3() const noexcept {
        return shownP3;
    }

    // The size of the drawable that the attachments of the frame have, which a new size of the surface changes only from the next frame.
    [[nodiscard]] int getWidth() const noexcept;
    [[nodiscard]] int getHeight() const noexcept;

  private:
    [[nodiscard]] WGPUTexture makeAttachment(WGPUTextureFormat attachmentFormat, const char* label) const;

    void configure();
    void releaseAttachments() noexcept;

    WGPUDevice device;
    WGPUSurface surface = nullptr;
    std::string canvas;
    Device::PixelFormat format;
    WGPUCompositeAlphaMode alphaMode = WGPUCompositeAlphaMode_Opaque;
    int sampleCount = 1;
    Surface::Size size;
    Surface::Size configuredSize;
    bool configured = false;
    bool stale = true;
    bool extended = false;
    bool askedP3 = false;
    bool shownP3 = false;
    WGPUTexture frameTexture = nullptr;
    WGPUTextureView frameView = nullptr;
    WGPUTexture multisampled = nullptr;
    WGPUTextureView multisampledView = nullptr;
    WGPUTexture depth = nullptr;
    WGPUTextureView depthView = nullptr;
    std::unique_ptr<ScaledDrawable> scaled;
};

} // namespace haylen::gpu::webgpu
