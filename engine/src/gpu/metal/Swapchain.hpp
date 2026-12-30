#pragma once

#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>

#include <chrono>
#include <memory>
#include <type_traits>
#include <utility>

#include "gpu/RetireQueue.hpp"
#include "gpu/metal/DrawableBacklog.hpp"
#include "gpu/metal/DrawableWaits.hpp"
#include "haylen/gpu/Surface.hpp"

namespace haylen::gpu::metal {

// The drawables of the `CAMetalLayer` that the platform made for the window, with the multisampled color and the depth and stencil attachments that swapchain passes draw into at the size of the drawable. Tile GPUs keep those attachments in tile memory alone, since no pass stores them.
class Swapchain final {
  public:
    // The color formats of a swapchain of standard range and of one of extended range, whose half floats the layer shows in the extended sRGB of the system, where values above 1 are light above the white of standard content.
    static constexpr MTLPixelFormat kStandardFormat = MTLPixelFormatBGRA8Unorm;
    static constexpr MTLPixelFormat kExtendedFormat = MTLPixelFormatRGBA16Float;
    static constexpr MTLPixelFormat kDepthFormat = MTLPixelFormatDepth32Float_Stencil8;

    // Whether a layer can show light above the white of standard content. The `CAMetalLayer` of tvOS offers no such mode, so its swapchains keep the standard range.
#if TARGET_OS_TV
    static constexpr bool kExtendedLayers = false;
#else
    static constexpr bool kExtendedLayers = true;
#endif

    // The objects that the swapchain lets go of wait in the retire queue of the device for the frame that the device records, which `frame` names.
    Swapchain(id<MTLDevice> metal, RetireQueue<id>& retired, const std::uint64_t& frame, int samples, bool tileMemory, bool extendedRange, bool displayP3, bool depthStencil);

    // The frames in flight may still draw the drawable and the attachments, which then wait for them in the retire queue.
    ~Swapchain();
    Swapchain(const Swapchain&) = delete;
    Swapchain& operator=(const Swapchain&) = delete;

    // Draws into the layer of the surface from the next frame. Throws `std::runtime_error` when the surface holds no `CAMetalLayer` or asks for a sample count other than the one the swapchain pipelines of the device were made for.
    void attach(const Surface& surface);
    void detach();
    void resize(const Surface::Size& size) noexcept;

    // Whether the frames wait for the refresh of the display, on macOS and Mac Catalyst.
    void setVsync(bool value) noexcept;

    [[nodiscard]] int getSampleCount() const noexcept {
        return sampleCount;
    }

    [[nodiscard]] bool isExtended() const noexcept {
        return extended;
    }

    [[nodiscard]] bool showsDisplayP3() const noexcept {
        return wideGamut;
    }

    [[nodiscard]] MTLPixelFormat getColorFormat() const noexcept {
        return extended ? kExtendedFormat : kStandardFormat;
    }

    // Whether the multisampled color and the depth and stencil attachments live in tile memory alone, so no pass can load them.
    [[nodiscard]] bool isMemoryless() const noexcept {
        return memoryless;
    }

    // Takes the drawable that the swapchain passes of the frame draw into, which the commit of the frame presents, as the first of them begins, and gives whether there is one. A surface without a layer or without pixels gives none, and neither does a layer that gave no drawable in time.
    [[nodiscard]] bool acquire();

    // Counts the wait of the last call of `acquire` beside the rest of the thread before the frame, with whether the GPU had finished every earlier frame as the wait ended.
    void countBacklog(std::chrono::steady_clock::duration rest, bool gpuIdle) noexcept {
        backlog.count(waited, rest, interval, gpuIdle);
    }

    // Whether the app leaves out the frame of this refresh, so the frames after a late one reach the refresh that they start for again.
    [[nodiscard]] bool leavesOutFrame() noexcept {
        return backlog.leaveOut();
    }

    // Counts the wait of the last call of `acquire`, with whether nothing but the layer can have caused a long one, and tells whether the layer holds its drawables back for good.
    [[nodiscard]] bool isWithheld(bool layerAlone) noexcept {
        waits.count(std::exchange(waited, {}), layerAlone);
        return waits.isWithheld();
    }

    [[nodiscard]] id<CAMetalDrawable> getDrawable() const noexcept {
        return drawable;
    }

    // Whether a pass of the frame that records drew the drawable, which its commit then presents.
    [[nodiscard]] bool isDrawn() const noexcept {
        return drawn;
    }

    [[nodiscard]] id<MTLTexture> getMultisampleTexture() const noexcept {
        return multisample;
    }

    [[nodiscard]] id<MTLTexture> getDepthTexture() const noexcept {
        return depth;
    }

    // Presents the drawable of the frame once the command buffer finished drawing it, or with `withWindow` keeps it for `presentScheduled`, which presents it in the transaction of Core Animation, and gives whether the frame drew one.
    bool present(id<MTLCommandBuffer> commands, bool withWindow);

    // Presents the drawable that `present` kept for the transaction of Core Animation, once the command buffer that draws it was scheduled.
    void presentScheduled();

  private:
    using ColorSpace = std::unique_ptr<std::remove_pointer_t<CGColorSpaceRef>, decltype(&CGColorSpaceRelease)>;

    [[nodiscard]] CFStringRef getColorSpaceName() const noexcept;
    void showExtendedRange() noexcept;
    void makeAttachments(NSUInteger pixelWidth, NSUInteger pixelHeight);
    [[nodiscard]] id<MTLTexture> makeAttachment(MTLPixelFormat format, int samples, NSUInteger pixelWidth, NSUInteger pixelHeight, NSString* label);

    id<MTLDevice> device = nil;
    RetireQueue<id>& retiredObjects;
    const std::uint64_t& recordingFrame;
    CAMetalLayer* layer = nil;
    id<CAMetalDrawable> drawable = nil;

    // The drawable that waits between the commit of its frame and its present in the transaction of Core Animation.
    id<CAMetalDrawable> scheduled = nil;

    // Whether a pass of the frame that records drew the drawable.
    bool drawn = false;

    // How long the last drawable took, and what the waits tell of the layer.
    std::chrono::steady_clock::duration waited{};
    DrawableWaits waits;
    DrawableBacklog backlog;

    // The end of the last wait for a drawable and the time from the one before it.
    std::chrono::steady_clock::time_point answered;
    std::chrono::steady_clock::duration interval{};

    id<MTLTexture> multisample = nil;
    id<MTLTexture> depth = nil;
    int width = 0;
    int height = 0;
    int sampleCount = 1;
    bool memoryless = false;

    // Whether the passes carry a depth and a stencil, and the size in pixels of the attachments that they draw with.
    bool keepsDepth = true;
    NSUInteger attachedWidth = 0;
    NSUInteger attachedHeight = 0;
    bool extended = false;
    bool wideGamut = false;
};

} // namespace haylen::gpu::metal
