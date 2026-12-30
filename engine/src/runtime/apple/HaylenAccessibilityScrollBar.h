#pragma once

#include <TargetConditionals.h>

#if TARGET_OS_OSX
#import <AppKit/AppKit.h>

#include "haylen/platform/AccessibilityElement.hpp"

NS_ASSUME_NONNULL_BEGIN

@class HaylenAccessibilityElement;

// The scroll bar that an area whose content scrolls gives the screen readers of AppKit, which scroll an area through its bar and have no other way to ask for a page. It shows nothing on the screen, tells where the content stands, with the items that show for a list, and hands the pages to the area.
@interface HaylenAccessibilityScrollBar : NSAccessibilityElement

- (instancetype)initWithArea:(HaylenAccessibilityElement*)area;

// Takes where the content stands and along which axis it scrolls. The bar counts from the left as the bars of AppKit do in every language, so a mirrored area, whose content starts at its right end, stands at 1 there and an increment brings it back toward its start.
- (void)updateFrom:(const haylen::platform::AccessibilityElement&)element;

@end

NS_ASSUME_NONNULL_END
#endif
