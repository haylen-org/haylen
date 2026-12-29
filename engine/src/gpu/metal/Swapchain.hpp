#pragma once

#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>

#include <chrono>
#include <functional>
#include <memory>
#include <type_traits>

#include "gpu/RetireQueue.hpp"
#include "haylen/gpu/Device.hpp"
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

    // The drawables of a layer whose display link paces the frames, the default of the system: the one that the display shows, the one that the next frame draws and one that lies free between them, so a frame never draws into the picture that the display just let go of. The link offers one drawable for each refresh, so no frame waits to be shown behind another.
    static constexpr NSUInteger kPacedDrawables = 3;

    // The drawables of a layer without a display link, where the wait for the next drawable is what paces the frames: only two let it wait until the display took the frame before, so the input of a frame reaches the screen at the next refresh it makes.
    static constexpr NSUInteger kDrawables = 2;

    // The objects that the swapchain lets go of wait in the retire queue of the device for the frame that the device records, which `frame` names.
    Swapchain(id<MTLDevice> metal, RetireQueue<id>& retired, const std::uint64_t& frame, int samples, bool tileMemory, bool extendedRange, bool displayP3);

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

    // Paces the frames of the window through the display link of its layer where the system has one, from macOS 14, iOS 17 and tvOS 17 on, which hands the swapchain the drawable of each frame on the main run loop and then calls `due`, and gives whether the system has it. The frames per second ask the display link for its rate, or for every refresh with 0. An empty `due` stops the display link, and the swapchain then takes its drawables from the layer again. A layer that the swapchain attaches later takes the display link too.
    bool pace(int framesPerSecond, std::function<void()> due);

    // Takes the drawable of the next frame ahead of its passes, which it keeps until a frame draws and presents it, and the size of the surface replaces one that it took at another size. A surface without a layer or without pixels takes none, and neither does a layer that gave no drawable in time.
    void prepare();

    // Takes the drawable that the swapchain pass of the frame draws into, which the commit of the frame presents. It fails where `prepare` takes none.
    [[nodiscard]] bool acquire();

    // Whether the layer gave no drawable for the limit of a silent GPU, as one does whose drawables the system never gives back.
    [[nodiscard]] bool isWithheld() const noexcept {
        return withheld >= gpu::Device::kSilenceLimit;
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

    void showExtendedRange() noexcept;
    void startLink();
    void stopLink() noexcept;
    void receive(id<CAMetalDrawable> offered);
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

    // How long the waits for a drawable took since the layer gave the last one.
    std::chrono::steady_clock::duration withheld{};

    // The display link that paces the window, its delegate, which the display link holds weakly, and what the pacing asked for. A call of the function holds it too, since the frame that it plays may pace the window anew or end the device.
    id link = nil;
    id linkDelegate = nil;
    std::shared_ptr<const std::function<void()>> paced;
    int pacedRate = 0;

    id<MTLTexture> multisample = nil;
    id<MTLTexture> depth = nil;
    int width = 0;
    int height = 0;
    int sampleCount = 1;
    bool memoryless = false;
    bool extended = false;
    bool wideGamut = false;
};

} // namespace haylen::gpu::metal
