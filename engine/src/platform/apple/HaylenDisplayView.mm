#import "platform/apple/HaylenDisplayView.h"

#if !TARGET_OS_OSX

#import "platform/apple/HaylenDisplay+Runtime.h"

@implementation HaylenDisplayView

// The layer is the one that the Metal device draws into, which the platform names by its class alone, since only the GPU devices include the headers of a graphics API.
+ (Class)layerClass {
    return NSClassFromString(@"CAMetalLayer");
}

- (void)layoutSubviews {
    [super layoutSubviews];
    [self.display layout];
}

- (void)didMoveToWindow {
    [super didMoveToWindow];
    [self.display moveToWindow];
}

@end

#endif
