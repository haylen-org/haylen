#pragma once

#include <TargetConditionals.h>

#if TARGET_OS_OSX
#import <AppKit/AppKit.h>
#else
#import <UIKit/UIKit.h>
#endif

NS_ASSUME_NONNULL_BEGIN

// A view whose transparent layer is a Metal layer that the GPU device draws into: the content of the GUIs over one native view, or the window once a device replaced a lost one. It takes no touch or click, since the views around it hand the pointer over its content to the app.
#if TARGET_OS_OSX
@interface HaylenMetalLayerView : NSView
#else
@interface HaylenMetalLayerView : UIView
#endif

@end

NS_ASSUME_NONNULL_END
