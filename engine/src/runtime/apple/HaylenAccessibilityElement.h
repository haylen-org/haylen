#pragma once

#include <TargetConditionals.h>

#if TARGET_OS_OSX
#import <AppKit/AppKit.h>
#else
#import <UIKit/UIKit.h>
#endif

#include <cstdint>

#include "platform/AccessibilityElements.hpp"

NS_ASSUME_NONNULL_BEGIN

@class HaylenAccessibilityView;

// An element of the UI of the app as the screen readers of Apple platforms see it, which hands the actions they ask of it to the engine. The view of the elements keeps one object for every element id, so a screen reader keeps its place while the tree changes, and the element reads its frame from the view whenever a screen reader asks for it, so it follows its parents as they move. On UIKit the element is also an item of the focus system, which only the element that holds the focus of the GUI can take, so the focus of UIKit follows the focus of the engine.
#if TARGET_OS_OSX
@interface HaylenAccessibilityElement : NSAccessibilityElement
#else
@interface HaylenAccessibilityElement : UIAccessibilityElement <UIFocusItem>
#endif

@property(nonatomic, readonly) std::uint64_t identifier;

// The number of the native view that the element shows, or 0, whose host the screen readers reach inside the element.
@property(nonatomic, readonly) std::uint64_t nativeView;

- (instancetype)initWithIdentifier:(std::uint64_t)identifier view:(HaylenAccessibilityView*)view;

// Takes what the element is, says and can do, and answers whether its bounds, the place of its content or its clip changed since the update before, which moves the frames that the screen reader reads of it or of its children.
- (BOOL)update:(const haylen::platform::AccessibilityElements::Entry&)entry;

#if TARGET_OS_OSX
// Asks the area that the element is for a page toward its end or its start, and answers whether its content goes on that way.
- (BOOL)scrollPage:(BOOL)forward;
#endif

@end

NS_ASSUME_NONNULL_END
