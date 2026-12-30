#include "gpu/metal/Swapchain.hpp"

#include <chrono>
#include <format>
#include <stdexcept>
#include <utility>

namespace haylen::gpu::metal {

// The swapchain holds the room of its drawable and its two attachments in the retire queue for as long as it lives.
Swapchain::Swapchain(id<MTLDevice> metal, RetireQueue<id>& retired, const std::uint64_t& frame, int samples, bool tileMemory, bool extendedRange, bool displayP3, bool depthStencil) : device(metal), retiredObjects(retired), recordingFrame(frame), sampleCount(samples), memoryless(tileMemory), keepsDepth(depthStencil), extended(extendedRange && kExtendedLayers), wideGamut(displayP3) {
    retired.hold(3).keep();
}

Swapchain::~Swapchain() {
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
    // A layer without a color space matches no colors, so a display of wide gamut would show the colors of sRGB stronger than the native views beside them.
    const ColorSpace space(CGColorSpaceCreateWithName(getColorSpaceName()), &CGColorSpaceRelease);
    layer.colorspace = space.get();
    if (extended) {
        showExtendedRange();
    }

    layer.framebufferOnly = YES;
    layer.opaque = surface.transparent ? NO : YES;
    setVsync(surface.vsync);
    resize(surface.size);
}

// A layer of standard range shows the encoded colors of Display P3 that the frame composer writes, while the extended sRGB of a layer of extended range already holds them.
CFStringRef Swapchain::getColorSpaceName() const noexcept {
    if (extended) {
        return kCGColorSpaceExtendedSRGB;
    }

    return wideGamut ? kCGColorSpaceDisplayP3 : kCGColorSpaceSRGB;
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
    retiredObjects.retire(drawable, recordingFrame);
    layer = nil;
    drawable = nil;
    drawn = false;
}

// The layer stretches its drawable over its bounds, so a drawable smaller than the window shows at the size of the window, and the window size needs nothing of the device.
void Swapchain::resize(const Surface::Size& size) noexcept {
    width = size.width;
    height = size.height;
}

// The drawables of a layer are few and the display waits for them, so a frame takes one only as the first of its passes draws into the window, after everything that it draws elsewhere, and gives it back at its commit. The passes of one frame share its drawable.
bool Swapchain::acquire() {
    if (drawn) {
        return true;
    }

    drawable = nil;
    if (layer == nil || width <= 0 || height <= 0) {
        return false;
    }

    const CGSize size = CGSizeMake(width, height);
    if (!CGSizeEqualToSize(layer.drawableSize, size)) {
        layer.drawableSize = size;
    }

    const std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
    @autoreleasepool {
        drawable = [layer nextDrawable];
    }

    const std::chrono::steady_clock::time_point end = std::chrono::steady_clock::now();
    waited = end - start;
    interval = end - std::exchange(answered, end);
    drawn = drawable != nil;
    if (drawn) {
        makeAttachments(drawable.texture.width, drawable.texture.height);
    }

    return drawn;
}

// A layer that presents with the transaction of Core Animation shows its drawable together with the changes of the other layers in the same transaction, such as the places of native views, so the frames that move them present that way, and every other frame presents as soon as the GPU drew it, without waiting for the GPU to schedule it. The command buffer keeps nothing that it draws into, so the texture of the drawable waits for the frame in the retire queue, also when the layer goes or takes another size meanwhile, while the drawable itself goes back to the layer.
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
    if (attachedWidth == pixelWidth && attachedHeight == pixelHeight) {
        return;
    }

    RetireQueue<id>::Hold rooms = retiredObjects.hold(2);
    id<MTLTexture> madeDepth = keepsDepth ? makeAttachment(kDepthFormat, sampleCount, pixelWidth, pixelHeight, @"haylen-swapchain-depth") : nil;
    id<MTLTexture> madeMultisample = sampleCount > 1 ? makeAttachment(getColorFormat(), sampleCount, pixelWidth, pixelHeight, @"haylen-swapchain-color") : nil;

    retiredObjects.retire(depth, recordingFrame);
    retiredObjects.retire(multisample, recordingFrame);
    depth = madeDepth;
    multisample = madeMultisample;
    attachedWidth = pixelWidth;
    attachedHeight = pixelHeight;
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
