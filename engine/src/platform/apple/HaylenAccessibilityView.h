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

// The view over the view of the app whose accessibility elements are the elements of the UI, which lets every touch and click through to the app. An assistive technology that asks the view for its elements, such as VoiceOver or Accessibility Inspector, makes the engine build the tree from then on.
#if TARGET_OS_OSX
@interface HaylenAccessibilityView : NSView
#else
@interface HaylenAccessibilityView : UIView
#endif

@property(class, nonatomic, readonly) HaylenAccessibilityView* shared;

// Whether an assistive technology asked for the elements since the process started, or VoiceOver runs.
@property(nonatomic, readonly) BOOL wanted;

#if TARGET_OS_OSX
- (void)attachToView:(NSView*)host;
#else
- (void)attachToView:(UIView*)host;
#endif

// Takes what an update of the elements of the UI changed, on the main thread, and keeps the elements, which every element object reads its frame from when a screen reader asks for it.
- (void)updateElements:(const std::shared_ptr<const haylen::platform::AccessibilityElements>&)elements changes:(const haylen::platform::AccessibilityElements::Changes&)changes;

// The part of an element that shows, in points of the view, or an empty frame for an element that the elements lack.
- (CGRect)frameOfElement:(std::uint64_t)identifier;

- (void)announce:(NSString*)text interrupt:(BOOL)interrupt;

@end

NS_ASSUME_NONNULL_END
