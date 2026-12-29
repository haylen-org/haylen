#include "gpu/metal/Swapchain.hpp"

#import <QuartzCore/CAMetalDisplayLink.h>

#include <algorithm>
#include <chrono>
#include <format>
#include <stdexcept>
#include <utility>

#import "gpu/metal/HaylenDisplayLinkDelegate.h"

namespace haylen::gpu::metal {

// The swapchain holds the room of its drawable and its two attachments in the retire queue for as long as it lives.
Swapchain::Swapchain(id<MTLDevice> metal, RetireQueue<id>& retired, const std::uint64_t& frame, int samples, bool tileMemory, bool extendedRange, bool displayP3) : device(metal), retiredObjects(retired), recordingFrame(frame), sampleCount(samples), memoryless(tileMemory), extended(extendedRange && kExtendedLayers), wideGamut(displayP3) {
    retired.hold(3).keep();
}

Swapchain::~Swapchain() {
    stopLink();
    retiredObjects.retire(drawable, recordingFrame);
    retiredObjects.retire(depth, recordingFrame);
    retiredObjects.retire(multisample, recordingFrame);
}

void Swapchain::attach(const Surface& surface) {
    if (surface.kind != SurfaceKind::MetalLayer || surface.layer == nullptr) {
        throw std::runtime_error("The Metal device draws only into a surface that holds a \"CAMetalLayer\".");
    }

    layer = (__bridge CAMetalLayer*)surface.layer;
    layer.device = device;
    layer.pixelFormat = getColorFormat();
    if (extended) {
        const ColorSpace space(CGColorSpaceCreateWithName(kCGColorSpaceExtendedSRGB), &CGColorSpaceRelease);
        layer.colorspace = space.get();
        showExtendedRange();
    } else if (wideGamut) {
        // A layer of standard range shows the encoded colors of Display P3 that the frame composer writes, while the extended sRGB of a layer of extended range already holds them.
        const ColorSpace space(CGColorSpaceCreateWithName(kCGColorSpaceDisplayP3), &CGColorSpaceRelease);
        layer.colorspace = space.get();
    }

    layer.framebufferOnly = YES;
    layer.maximumDrawableCount = kDrawables;
    layer.opaque = surface.transparent ? NO : YES;
    setVsync(surface.vsync);
    resize(surface.size);

    if (paced != nullptr) {
        startLink();
    }
}

#if TARGET_OS_TV
void Swapchain::showExtendedRange() noexcept {}
#else
void Swapchain::showExtendedRange() noexcept {
    layer.wantsExtendedDynamicRangeContent = YES;
}
#endif

#if TARGET_OS_OSX || TARGET_OS_MACCATALYST
void Swapchain::setVsync(bool value) noexcept {
    layer.displaySyncEnabled = value ? YES : NO;
}
#else
// A layer of iOS, tvOS and visionOS always shows its frames at the refresh of the display.
void Swapchain::setVsync(bool) noexcept {}
#endif

// The frame that records may draw the drawable already, which then waits for the frame in the retire queue, while the next drawable takes a room of its own.
void Swapchain::detach() {
    retiredObjects.hold().keep();
    stopLink();
    retiredObjects.retire(drawable, recordingFrame);
    layer = nil;
    drawable = nil;
    drawn = false;
}

// The layer stretches its drawable over its bounds, so a drawable smaller than the window shows at the size of the window, and the window size needs nothing of the device.
void Swapchain::resize(const Surface::Size& size) noexcept {
    width = size.width;
    height = size.height;

    // The display link offers drawables of the size of the layer, which takes the new size for the next one.
    if (link != nil && width > 0 && height > 0) {
        layer.drawableSize = CGSizeMake(width, height);
    }
}

bool Swapchain::pace(int framesPerSecond, std::function<void()> due) {
    if (@available(macOS 14.0, iOS 17.0, tvOS 17.0, *)) {
        paced = due ? std::make_shared<const std::function<void()>>(std::move(due)) : nullptr;
        pacedRate = framesPerSecond;
        if (paced == nullptr) {
            stopLink();
            return true;
        }

        if (layer != nil) {
            startLink();
        }

        return true;
    }

    return false;
}

// The display link offers a drawable once the display took the frame before, at the latency of one frame, the least it allows, so the frame that the drawable comes with shows at the next refresh it makes. It runs in every mode of the run loop, so the frames of a live resize of a macOS window come at the refreshes too, each one played as it is offered, while its drawable still fits.
void Swapchain::startLink() {
    if (@available(macOS 14.0, iOS 17.0, tvOS 17.0, *)) {
        if (link == nil) {
            // clang-format off
            HaylenDisplayLinkDelegate* delegate = [[HaylenDisplayLinkDelegate alloc] initWithUpdate:[this](id<CAMetalDrawable> offered) {
                receive(offered);
            }];
            // clang-format on
            layer.maximumDrawableCount = kPacedDrawables;
            CAMetalDisplayLink* made = [[CAMetalDisplayLink alloc] initWithMetalLayer:layer];
            made.delegate = delegate;
            made.preferredFrameLatency = 1.0F;
            [made addToRunLoop:NSRunLoop.mainRunLoop forMode:NSRunLoopCommonModes];
            link = made;
            linkDelegate = delegate;
        }

        if (width > 0 && height > 0) {
            layer.drawableSize = CGSizeMake(width, height);
        }

        const auto rate = static_cast<float>(pacedRate);
        CAMetalDisplayLink* current = link;
        current.preferredFrameRateRange = pacedRate > 0 ? CAFrameRateRangeMake(rate, rate, rate) : CAFrameRateRangeDefault;
    }
}

// A drawable that the display link offered and no frame drew goes back to the layer at once.
void Swapchain::stopLink() noexcept {
    if (link == nil) {
        return;
    }

    [link invalidate];
    link = nil;
    linkDelegate = nil;
    layer.maximumDrawableCount = kDrawables;

    if (!drawn) {
        drawable = nil;
    }
}

// The drawable of an update that no frame drew goes back to the layer as the next one comes, so frames that draw nothing, such as those of an app under a native screen, never hold the drawables of the layer. A drawable that a frame drew and has not presented yet, as while the debugger holds the frame, stays with that frame, and the frame that the call plays then draws nothing into the window. That frame may replace a lost device and end this swapchain, so nothing here runs after the call.
void Swapchain::receive(id<CAMetalDrawable> offered) {
    if (!drawn) {
        drawable = offered;
    }

    const std::shared_ptr<const std::function<void()>> due = paced;
    (*due)();
}

// A drawable that no frame drew holds no command of the GPU, so one that the wait for the display or the display link took before the surface resized goes back to the layer at once, which keeps the layer from running out of drawables. A frame keeps the drawable it drew until it presents it. While the display link paces the window, the drawables come from it alone.
void Swapchain::prepare() {
    const bool fits = drawable != nil && static_cast<int>(drawable.texture.width) == width && static_cast<int>(drawable.texture.height) == height;
    if (fits || drawn) {
        return;
    }

    drawable = nil;

    if (link != nil || layer == nil || width <= 0 || height <= 0) {
        return;
    }

    const CGSize size = CGSizeMake(width, height);
    if (!CGSizeEqualToSize(layer.drawableSize, size)) {
        layer.drawableSize = size;
    }

    // A layer gives up on a drawable after a second, so the time in which something stops the process counts as one second at most.
    constexpr std::chrono::seconds kLongestWait{1};
    const std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
    @autoreleasepool {
        drawable = [layer nextDrawable];
    }

    withheld = drawable != nil ? std::chrono::steady_clock::duration::zero() : withheld + std::min<std::chrono::steady_clock::duration>(std::chrono::steady_clock::now() - start, kLongestWait);
}

// The attachments follow the drawable of the frame, also one that the display link offered.
bool Swapchain::acquire() {
    prepare();
    drawn = drawable != nil;
    if (drawn) {
        makeAttachments(drawable.texture.width, drawable.texture.height);
    }

    return drawn;
}

// A drawable that the frame did not draw stays for the next frame. A layer that presents with the transaction of Core Animation shows its drawable together with the changes of the other layers in the same transaction, such as the places of native views, so the frames that move them present that way, and every other frame presents as soon as the GPU drew it, without waiting for the GPU to schedule it. The command buffer keeps nothing that it draws into, so the texture of the drawable waits for the frame in the retire queue, also when the layer goes or takes another size meanwhile, while the drawable itself goes back to the layer.
bool Swapchain::present(id<MTLCommandBuffer> commands, bool withWindow) {
    if (!drawn) {
        return false;
    }

    retiredObjects.hold().keep();
    retiredObjects.retire(drawable.texture, recordingFrame);
    drawn = false;

    const BOOL transacted = withWindow ? YES : NO;
    if (layer.presentsWithTransaction != transacted) {
        layer.presentsWithTransaction = transacted;
    }

    if (withWindow) {
        scheduled = drawable;
    } else {
        [commands presentDrawable:drawable];
    }

    drawable = nil;
    return true;
}

void Swapchain::presentScheduled() {
    if (scheduled == nil) {
        return;
    }

    [scheduled present];
    scheduled = nil;
}

// The attachments of the old size may still be drawn by frames in flight, so they wait for them in the retire queue, while the new ones take rooms of their own.
void Swapchain::makeAttachments(NSUInteger pixelWidth, NSUInteger pixelHeight) {
    if (depth != nil && depth.width == pixelWidth && depth.height == pixelHeight) {
        return;
    }

    RetireQueue<id>::Hold rooms = retiredObjects.hold(2);
    id<MTLTexture> madeDepth = makeAttachment(kDepthFormat, sampleCount, pixelWidth, pixelHeight, @"haylen-swapchain-depth");
    id<MTLTexture> madeMultisample = sampleCount > 1 ? makeAttachment(getColorFormat(), sampleCount, pixelWidth, pixelHeight, @"haylen-swapchain-color") : nil;

    retiredObjects.retire(depth, recordingFrame);
    retiredObjects.retire(multisample, recordingFrame);
    depth = madeDepth;
    multisample = madeMultisample;
    rooms.keep();
}

id<MTLTexture> Swapchain::makeAttachment(MTLPixelFormat format, int samples, NSUInteger pixelWidth, NSUInteger pixelHeight, NSString* label) {
    MTLTextureDescriptor* desc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:format width:pixelWidth height:pixelHeight mipmapped:NO];
    desc.textureType = samples > 1 ? MTLTextureType2DMultisample : MTLTextureType2D;
    desc.sampleCount = static_cast<NSUInteger>(samples);
    desc.usage = MTLTextureUsageRenderTarget;
    desc.storageMode = memoryless ? MTLStorageModeMemoryless : MTLStorageModePrivate;

    id<MTLTexture> texture = [device newTextureWithDescriptor:desc];
    if (texture == nil) {
        throw std::runtime_error(std::format("The GPU has no memory for the attachments of a swapchain of {}x{} pixels.", pixelWidth, pixelHeight));
    }

    texture.label = label;
    return texture;
}

} // namespace haylen::gpu::metal
