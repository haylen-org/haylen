#pragma once

#import <Foundation/Foundation.h>

#include "gpu/FrameHold.hpp"

NS_ASSUME_NONNULL_BEGIN

// A frame of a pixel buffer that the Metal device shows without a copy: the texture that Core Video made over the buffer and the release of its producer, which runs when the device lets go of the hold after the GPU read the frame last.
@interface HaylenFrameHold : NSObject

- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;

- (instancetype)initWithTexture:(id)texture hold:(haylen::gpu::FrameHold)hold;

@end

NS_ASSUME_NONNULL_END
