#import "runtime/apple/HaylenNativeOverlayView.h"

@implementation HaylenNativeOverlayView

// The layer is the one that the Metal device draws into, which the platform names by its class alone, since only the GPU devices include the headers of a graphics API.
#if TARGET_OS_OSX
- (instancetype)initWithFrame:(NSRect)frame {
    self = [super initWithFrame:frame];
    self.wantsLayer = YES;
    self.layer.opaque = NO;
    return self;
}

- (CALayer*)makeBackingLayer {
    return [NSClassFromString(@"CAMetalLayer") layer];
}

- (NSView*)hitTest:(NSPoint)point {
    return nil;
}
#else
+ (Class)layerClass {
    return NSClassFromString(@"CAMetalLayer");
}

- (instancetype)initWithFrame:(CGRect)frame {
    self = [super initWithFrame:frame];
    self.userInteractionEnabled = NO;
    self.opaque = NO;
    self.layer.opaque = NO;
    return self;
}
#endif

@end
