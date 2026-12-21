#pragma once

#include <TargetConditionals.h>

#if !TARGET_OS_OSX && !TARGET_OS_TV
#import <UIKit/UIKit.h>

NS_ASSUME_NONNULL_BEGIN

@class HaylenNativeViewHost;

// The drag of a `cooperative` native view: it hands the finger that lands on the view to the view of the app from the start, so the GUI follows the press where it began, and takes the finger from the view once it travels past the slop along an axis that an area of the GUI around the node drags, as a list that scrolls takes a drag from a map in it. The view of the plugin keeps a drag along another axis, a tap and a gesture of several fingers, and its own gestures wait until the drag fails.
@interface HaylenNativeViewDrag : UIGestureRecognizer

- (instancetype)initWithHost:(HaylenNativeViewHost*)host;

@end

NS_ASSUME_NONNULL_END
#endif
