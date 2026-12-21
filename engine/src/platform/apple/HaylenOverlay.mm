#import "platform/apple/HaylenOverlay+Runtime.h"

#import "platform/apple/HaylenOverlayItem+Runtime.h"

@implementation HaylenOverlay {
    NSString* plugin;
    HaylenOverlayLayer* layer;
}

- (instancetype)initWithIdentifier:(NSString*)identifier layer:(HaylenOverlayLayer*)overlayLayer {
    self = [super init];
    plugin = [identifier copy];
    layer = overlayLayer;
    return self;
}

#if TARGET_OS_OSX
- (HaylenOverlayItem*)addView:(NSView*)view placement:(HaylenPlacement*)placement {
#else
- (HaylenOverlayItem*)addView:(UIView*)view placement:(HaylenPlacement*)placement {
#endif
    HaylenOverlayItem* item = [[HaylenOverlayItem alloc] initWithView:view placement:placement key:[layer nextKeyOf:plugin]];
    [layer addItem:item];
    return item;
}

@end
