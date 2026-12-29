#pragma once

#include <TargetConditionals.h>

#if TARGET_OS_OSX
#import <AppKit/AppKit.h>
#else
#import <UIKit/UIKit.h>
#endif

#include <cstdint>
#include <memory>

#include "platform/AccessibilityElements.hpp"

NS_ASSUME_NONNULL_BEGIN

@class HaylenAccessibilityElement;
@class HaylenNativeViewsLayer;

// The view over the view of the app whose accessibility elements are the elements of the UI, which lets every touch and click through to the app. On UIKit it is also the focus environment of the elements, which keeps the focus of the focus system on the element that holds the focus of the GUI. An assistive technology that asks the view for its elements, such as VoiceOver or Accessibility Inspector, makes the engine build the tree from then on.
#if TARGET_OS_OSX
@interface HaylenAccessibilityView : NSView
#else
@interface HaylenAccessibilityView : UIView
#endif

// Whether an assistive technology asked for the elements since the process started, or VoiceOver runs.
@property(nonatomic, readonly) BOOL wanted;

// Whether the view holds the elements of the GUIs on an output, which lie in the pixels of the window of the output instead of the drawable of the app.
@property(nonatomic) BOOL output;

// Lies over a view, the view of the app or the content of the window of an output, and places the host of each native view of the layer, where there is one, right after the element of its node, so a screen reader moves from the elements of the GUI into the view and on in the order of the GUI.
#if TARGET_OS_OSX
- (void)attachToView:(NSView*)host nativeViews:(nullable HaylenNativeViewsLayer*)nativeViews;
#else
- (void)attachToView:(UIView*)host nativeViews:(nullable HaylenNativeViewsLayer*)nativeViews;
#endif

// Takes what an update of the elements of the UI changed, on the main thread, and keeps the elements, which every element object reads its frame from when a screen reader asks for it.
- (void)updateElements:(const std::shared_ptr<const haylen::platform::AccessibilityElements>&)elements changes:(const haylen::platform::AccessibilityElements::Changes&)changes;

// The part of an element that shows, in points of the view, or an empty frame for an element that the elements lack.
- (CGRect)frameOfElement:(std::uint64_t)identifier;

#if !TARGET_OS_OSX
// Asks the nearest area around an element that scrolls along the direction for a page, whose end the screen reader hears once the page shows, and answers whether an area takes it.
- (BOOL)scrollElement:(std::uint64_t)identifier direction:(UIAccessibilityScrollDirection)direction;
#endif

#if !TARGET_OS_OSX
// The element that holds the focus of the GUI and takes the focus of UIKit, or nil while the focus of the GUI is on no element or on a native view, whose host takes the focus of UIKit instead.
@property(nonatomic, readonly, nullable) HaylenAccessibilityElement* pinned;
#endif

- (void)announce:(NSString*)text interrupt:(BOOL)interrupt;

@end

NS_ASSUME_NONNULL_END
