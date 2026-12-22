#import "gpu/metal/HaylenFrameHold.h"

#include <utility>

@implementation HaylenFrameHold {
    NSArray* textures;
    haylen::gpu::FrameHold hold;
}

- (instancetype)initWithTextures:(NSArray*)value hold:(haylen::gpu::FrameHold)release {
    self = [super init];
    textures = value;
    hold = std::move(release);
    return self;
}

@end
