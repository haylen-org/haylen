#import "runtime/apple/HaylenVideoStream+Runtime.h"

#include <cstddef>
#include <cstdint>
#include <utility>

#include "haylen/core/Log.hpp"
#include "platform/BoundaryGuard.hpp"

using haylen::core::Log;
using haylen::platform::BoundaryGuard;
using haylen::platform::VideoStream;
using ExternalFrame = haylen::gpu::Device::ExternalFrame;
using PixelFormat = haylen::gpu::Device::PixelFormat;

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
        const OSType type = CVPixelBufferGetPixelFormatType(pixelBuffer);
        const std::size_t width = CVPixelBufferGetWidth(pixelBuffer);
        const std::size_t height = CVPixelBufferGetHeight(pixelBuffer);
        const bool format = type == kCVPixelFormatType_32BGRA || type == kCVPixelFormatType_32RGBA;
        if (CVPixelBufferGetIOSurface(pixelBuffer) == nullptr || !format || !std::in_range<int>(width) || !std::in_range<int>(height)) {
            Log::error("A video stream shows a pixel buffer without a copy only over an IOSurface in the 32-bit BGRA or RGBA pixel format, so the frame was dropped. Make the buffer in a pool of pixel buffers with the properties of an IOSurface, as the camera does, or push its pixels with \"push(_:width:height:stride:timestamp:)\".");
            return NO;
        }

        CVPixelBufferRetain(pixelBuffer);
        ExternalFrame frame{.kind = ExternalFrame::Kind::PixelBuffer, .handle = reinterpret_cast<std::uintptr_t>(pixelBuffer), .width = static_cast<int>(width), .height = static_cast<int>(height), .format = type == kCVPixelFormatType_32BGRA ? PixelFormat::Bgra8 : PixelFormat::Rgba8, .release = [pixelBuffer]() { CVPixelBufferRelease(pixelBuffer); }};
        stream->push(std::move(frame), timestamp);
        return YES;
    });
    // clang-format on
}

@end
