#import "runtime/apple/HaylenVideoStream+Runtime.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>

#include "haylen/core/Log.hpp"
#include "haylen/platform/BoundaryGuard.hpp"

using haylen::core::Log;
using haylen::platform::BoundaryGuard;
using haylen::platform::VideoStream;
using ExternalFrame = haylen::gpu::Device::ExternalFrame;

@implementation HaylenVideoStream {
    std::shared_ptr<VideoStream> stream;
}

- (instancetype)initWithStream:(std::shared_ptr<VideoStream>)value {
    self = [super init];
    stream = std::move(value);
    return self;
}

- (HaylenVideoStreamFormat)format {
    return stream->getFormat() == VideoStream::Format::Rgba8 ? HaylenVideoStreamFormatRGBA8 : HaylenVideoStreamFormatBGRA8;
}

- (BOOL)pushPixels:(const void*)pixels width:(NSInteger)width height:(NSInteger)height stride:(NSInteger)stride timestamp:(NSTimeInterval)timestamp {
    // clang-format off
    return BoundaryGuard::run(__func__, NO, [&]() -> BOOL {
        if (pixels == nullptr || stride < 0 || !std::in_range<int>(width) || !std::in_range<int>(height)) {
            Log::error("A video frame needs pixels, a width and a height that fit a 32-bit integer and a stride of 0 or more, so it was dropped.");
            return NO;
        }

        stream->push(static_cast<const std::byte*>(pixels), static_cast<int>(width), static_cast<int>(height), static_cast<std::size_t>(stride), timestamp);
        return YES;
    });
    // clang-format on
}

- (BOOL)pushPixelBuffer:(CVPixelBufferRef)pixelBuffer timestamp:(NSTimeInterval)timestamp {
    // clang-format off
    return BoundaryGuard::run(__func__, NO, [&]() -> BOOL {
        const std::size_t width = CVPixelBufferGetWidth(pixelBuffer);
        const std::size_t height = CVPixelBufferGetHeight(pixelBuffer);
        std::optional<ExternalFrame> frame = [HaylenVideoStream describePixelBuffer:pixelBuffer];
        if (CVPixelBufferGetIOSurface(pixelBuffer) == nullptr || !frame || !std::in_range<int>(width) || !std::in_range<int>(height)) {
            Log::error("A video stream shows a pixel buffer without a copy only over an IOSurface in the 32-bit BGRA or RGBA pixel format or in video of 8 or 10 bits in two planes, so the frame was dropped. Make the buffer in a pool of pixel buffers with the properties of an IOSurface, as the camera does, or push its pixels with \"push(_:width:height:stride:timestamp:)\".");
            return NO;
        }

        CVPixelBufferRetain(pixelBuffer);
        frame->handle = reinterpret_cast<std::uintptr_t>(pixelBuffer);
        frame->width = static_cast<int>(width);
        frame->height = static_cast<int>(height);
        frame->release = [pixelBuffer]() { CVPixelBufferRelease(pixelBuffer); };
        stream->push(std::move(*frame), timestamp);
        return YES;
    });
    // clang-format on
}

// The format and the range of a pixel buffer come from its pixel format, and the matrix of its video from its attachment, which the camera and the decoders of the system set, or BT.709 without one.
+ (std::optional<ExternalFrame>)describePixelBuffer:(CVPixelBufferRef)pixelBuffer {
    ExternalFrame frame{.kind = haylen::gpu::FrameKind::PixelBuffer};
    switch (CVPixelBufferGetPixelFormatType(pixelBuffer)) {
    case kCVPixelFormatType_32RGBA:
        frame.format = haylen::gpu::FrameFormat::Rgba8;
        break;
    case kCVPixelFormatType_32BGRA:
        frame.format = haylen::gpu::FrameFormat::Bgra8;
        break;
    case kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange:
        frame.format = haylen::gpu::FrameFormat::Nv12;
        frame.range = haylen::gpu::ColorRange::Video;
        break;
    case kCVPixelFormatType_420YpCbCr8BiPlanarFullRange:
        frame.format = haylen::gpu::FrameFormat::Nv12;
        frame.range = haylen::gpu::ColorRange::Full;
        break;
    case kCVPixelFormatType_420YpCbCr10BiPlanarVideoRange:
        frame.format = haylen::gpu::FrameFormat::P010;
        frame.range = haylen::gpu::ColorRange::Video;
        break;
    case kCVPixelFormatType_420YpCbCr10BiPlanarFullRange:
        frame.format = haylen::gpu::FrameFormat::P010;
        frame.range = haylen::gpu::ColorRange::Full;
        break;
    default:
        return std::nullopt;
    }

    if (!ExternalFrame::isVideo(frame.format)) {
        return frame;
    }

    frame.matrix = haylen::gpu::ColorMatrix::Bt709;
    const CFTypeRef matrix = CVBufferCopyAttachment(pixelBuffer, kCVImageBufferYCbCrMatrixKey, nullptr);
    if (matrix == nullptr) {
        return frame;
    }

    if (CFEqual(matrix, kCVImageBufferYCbCrMatrix_ITU_R_601_4)) {
        frame.matrix = haylen::gpu::ColorMatrix::Bt601;
    } else if (CFEqual(matrix, kCVImageBufferYCbCrMatrix_ITU_R_2020)) {
        frame.matrix = haylen::gpu::ColorMatrix::Bt2020;
    }

    CFRelease(matrix);
    return frame;
}

@end
