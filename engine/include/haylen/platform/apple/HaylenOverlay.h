#pragma once

#include <TargetConditionals.h>

#import <Foundation/Foundation.h>

#if TARGET_OS_OSX
#import <AppKit/AppKit.h>
#else
#import <UIKit/UIKit.h>
#endif

#import "haylen/platform/apple/HaylenPlacement.h"

NS_ASSUME_NONNULL_BEGIN

@class HaylenOverlayItem;

// Places native views of a plugin over the app, such as a banner. Touches and clicks reach the views of the overlay where they are and the app everywhere else. The overlay places its views again when the window changes size or turns, and a view added before the window exists shows once it does. On iOS, tvOS and Mac Catalyst the views never take the focus, so the remote of the TV and the keyboard keep driving the app.
NS_SWIFT_UI_ACTOR
@interface HaylenOverlay : NSObject

- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;

#if TARGET_OS_OSX
- (HaylenOverlayItem*)addView:(NSView*)view placement:(HaylenPlacement*)placement NS_SWIFT_NAME(add(_:placement:));
#else
- (HaylenOverlayItem*)addView:(UIView*)view placement:(HaylenPlacement*)placement NS_SWIFT_NAME(add(_:placement:));
#endif

@end

NS_ASSUME_NONNULL_END
