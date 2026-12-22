#pragma once

#import <Foundation/Foundation.h>

#include "gpu/FrameHold.hpp"

NS_ASSUME_NONNULL_BEGIN

// A frame of a pixel buffer or an IOSurface that the Metal device shows without a copy: the textures that Core Video made over the planes of the buffer, the pixel buffer over an IOSurface and the release of its producer, which runs when the device lets go of the hold after the GPU read the frame last.
@interface HaylenFrameHold : NSObject

- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;

- (instancetype)initWithTextures:(NSArray*)textures hold:(haylen::gpu::FrameHold)hold;

@end

NS_ASSUME_NONNULL_END
