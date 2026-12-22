#pragma once

#import "haylen/platform/apple/HaylenVideoStream.h"

#include <memory>
#include <optional>

#include "haylen/gpu/Device.hpp"
#include "haylen/platform/VideoStream.hpp"

NS_ASSUME_NONNULL_BEGIN

// The engine stream behind the video stream that a plugin pushes into.
@interface HaylenVideoStream ()

- (instancetype)initWithStream:(std::shared_ptr<haylen::platform::VideoStream>)stream;

// The frame of a pixel buffer that a stream shows without a copy, with its format, matrix and range but without its buffer, or nothing for a pixel format that no stream shows.
+ (std::optional<haylen::gpu::Device::ExternalFrame>)describePixelBuffer:(CVPixelBufferRef)pixelBuffer;

@end

NS_ASSUME_NONNULL_END
