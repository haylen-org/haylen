#pragma once

#include <TargetConditionals.h>

#if TARGET_OS_OSX
#import <AppKit/AppKit.h>
#else
#import <UIKit/UIKit.h>
#endif

NS_ASSUME_NONNULL_BEGIN

// The view of an overlay of the native views, whose transparent layer is the Metal layer that the GPU device draws the content of the GUIs over one native view into. It takes no touch or click, since the touch regions of the view under it hand the pointer over its content to the app.
#if TARGET_OS_OSX
@interface HaylenNativeOverlayView : NSView
#else
@interface HaylenNativeOverlayView : UIView
#endif

@end

NS_ASSUME_NONNULL_END
