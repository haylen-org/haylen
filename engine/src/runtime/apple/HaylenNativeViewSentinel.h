#pragma once

#include <TargetConditionals.h>

#if TARGET_OS_OSX
#import <AppKit/AppKit.h>

NS_ASSUME_NONNULL_BEGIN

@class HaylenNativeViewHost;

// A view without content on one side of the view of a plugin in the key view loop of its window, which tells its host that Tab or Shift and Tab left the view of the plugin once it becomes the first responder.
@interface HaylenNativeViewSentinel : NSView

- (instancetype)initWithHost:(HaylenNativeViewHost*)host forward:(BOOL)forward;

@end

NS_ASSUME_NONNULL_END
#endif
