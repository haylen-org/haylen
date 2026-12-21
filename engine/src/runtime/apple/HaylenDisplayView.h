#pragma once

#include <TargetConditionals.h>

#if !TARGET_OS_OSX

#import <UIKit/UIKit.h>

NS_ASSUME_NONNULL_BEGIN

@class HaylenDisplay;

// The view of a display that a plugin provides, whose layer is the Metal layer that the GPU device draws the output of the app into, and which reports every new size to its display.
@interface HaylenDisplayView : UIView

@property(nonatomic, weak, nullable) HaylenDisplay* display;

@end

NS_ASSUME_NONNULL_END

#endif
