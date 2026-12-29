#pragma once

#include <TargetConditionals.h>

#if TARGET_OS_OSX
#import <AppKit/AppKit.h>

NS_ASSUME_NONNULL_BEGIN

@class HaylenAccessibilityElement;

// The scroll bar that an area whose content scrolls gives the screen readers of AppKit, which scroll an area through its bar and have no other way to ask for a page. It shows nothing on the screen, tells where the content stands and hands the pages to the area.
@interface HaylenAccessibilityScrollBar : NSAccessibilityElement

- (instancetype)initWithArea:(HaylenAccessibilityElement*)area;

// Takes where the content stands, from 0 at its start to 1 at its end, and whether it scrolls from side to side.
- (void)updatePosition:(float)position sideways:(BOOL)sideways;

@end

NS_ASSUME_NONNULL_END
#endif
