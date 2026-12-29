#import "runtime/apple/HaylenAccessibilityScrollBar.h"

#if TARGET_OS_OSX
#import "runtime/apple/HaylenAccessibilityElement.h"

@implementation HaylenAccessibilityScrollBar {
    __weak HaylenAccessibilityElement* scrolled;
    float place;
}

- (instancetype)initWithArea:(HaylenAccessibilityElement*)area {
    self = [super init];
    scrolled = area;
    self.accessibilityParent = area;
    self.accessibilityRole = NSAccessibilityScrollBarRole;
    self.accessibilityMinValue = @0;
    self.accessibilityMaxValue = @1;
    self.accessibilityEnabled = YES;
    return self;
}

- (void)updatePosition:(float)position sideways:(BOOL)sideways {
    const bool moved = place != position;
    place = position;
    self.accessibilityOrientation = sideways ? NSAccessibilityOrientationHorizontal : NSAccessibilityOrientationVertical;
    [super setAccessibilityValue:@(position)];
    if (moved) {
        NSAccessibilityPostNotification(self, NSAccessibilityValueChangedNotification);
    }
}

// The bar lies where its area does, since the app draws no bar unless it asks for one.
- (NSRect)accessibilityFrame {
    HaylenAccessibilityElement* area = scrolled;
    return area != nil ? area.accessibilityFrame : NSZeroRect;
}

- (BOOL)accessibilityPerformIncrement {
    return [scrolled scrollPage:YES];
}

- (BOOL)accessibilityPerformDecrement {
    return [scrolled scrollPage:NO];
}

// A place that a reader asks for moves the content a page toward it.
- (void)setAccessibilityValue:(id)value {
    if (![value isKindOfClass:[NSNumber class]] || [value floatValue] == place) {
        return;
    }

    [scrolled scrollPage:[value floatValue] > place];
}

- (BOOL)isAccessibilitySelectorAllowed:(SEL)selector {
    return selector == @selector(setAccessibilityValue:) || [super isAccessibilitySelectorAllowed:selector];
}

@end
#endif
