#import "platform/apple/HaylenOverlayItem+Runtime.h"

#import "platform/apple/HaylenOverlayLayer.h"

@implementation HaylenOverlayItem {
    BOOL shown;
}

#if TARGET_OS_OSX
- (instancetype)initWithView:(NSView*)content placement:(HaylenPlacement*)where key:(NSString*)name {
#else
- (instancetype)initWithView:(UIView*)content placement:(HaylenPlacement*)where key:(NSString*)name {
#endif
    self = [super init];
    self.view = content;
    self.placement = where;
    self.key = name;
    self.constraints = @[];
    shown = YES;
    return self;
}

- (BOOL)isVisible {
    return shown;
}

- (void)setVisible:(BOOL)value {
    shown = value;
    [self.layer placeItem:self];
}

// The overlay lays out the views it just placed first, so the bounds hold right after the view was added or moved.
- (CGRect)bounds {
#if TARGET_OS_OSX
    [self.layer layoutSubtreeIfNeeded];
#else
    [self.layer layoutIfNeeded];
#endif
    return self.view.frame;
}

- (void)updatePlacement:(HaylenPlacement*)value {
    self.placement = value;
    [self.layer placeItem:self];
}

- (void)remove {
    [self.layer removeItem:self];
}

@end
