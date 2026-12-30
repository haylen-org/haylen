#import "runtime/apple/HaylenAccessibilityScrollBar.h"

#if TARGET_OS_OSX
#import "runtime/apple/HaylenAccessibilityElement.h"
#import "runtime/apple/Strings.hpp"

using haylen::platform::AccessibilityElement;

@implementation HaylenAccessibilityScrollBar {
    __weak HaylenAccessibilityElement* scrolled;
    float place;
    BOOL mirrored;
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

- (void)updateFrom:(const AccessibilityElement&)element {
    mirrored = element.has(AccessibilityElement::Mirrored);
    const float position = mirrored ? 1.0F - element.scrollPosition : element.scrollPosition;
    const bool moved = place != position;
    place = position;
    self.accessibilityOrientation = element.has(AccessibilityElement::Sideways) ? NSAccessibilityOrientationHorizontal : NSAccessibilityOrientationVertical;
    [super setAccessibilityValue:@(position)];
    self.accessibilityValueDescription = element.itemsShown.empty() ? nil : haylen::platform::apple::Strings::toNSString(element.itemsShown);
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
    return [scrolled scrollPage:!mirrored];
}

- (BOOL)accessibilityPerformDecrement {
    return [scrolled scrollPage:mirrored];
}

// A place that a reader asks for moves the content a page toward it.
- (void)setAccessibilityValue:(id)value {
    if (![value isKindOfClass:[NSNumber class]] || [value floatValue] == place) {
        return;
    }

    [scrolled scrollPage:([value floatValue] > place) != mirrored];
}

- (BOOL)isAccessibilitySelectorAllowed:(SEL)selector {
    return selector == @selector(setAccessibilityValue:) || [super isAccessibilitySelectorAllowed:selector];
}

@end
#endif
