#import "gpu/metal/HaylenFrameHold.h"

#include <utility>

@implementation HaylenFrameHold {
    id texture;
    haylen::gpu::FrameHold hold;
}

- (instancetype)initWithTexture:(id)value hold:(haylen::gpu::FrameHold)release {
    self = [super init];
    texture = value;
    hold = std::move(release);
    return self;
}

@end
