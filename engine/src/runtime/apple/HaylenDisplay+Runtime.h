#pragma once

#import "haylen/platform/apple/HaylenDisplay.h"

@class CADisplayLink;

#if !TARGET_OS_OSX

NS_ASSUME_NONNULL_BEGIN

// The display of a plugin, which `HaylenPluginContext` adds to the displays of the engine over the view that the plugin hands it.
@interface HaylenDisplay ()

- (instancetype)initWithIdentifier:(NSString*)identifier plugin:(NSString*)plugin title:(NSString*)title view:(UIView*)view;

// Reports the size of the view of the display, which changes the display and the size of its surface.
- (void)layout;

// Follows the view of the display into a window or out of it, which gives the display its scale and the refreshes of its frames.
- (void)moveToWindow;

// Whether the plugin removed the display, whose name is then free.
@property(nonatomic, readonly, getter=isRemoved) BOOL removed;

// The view of the display while it shows the app in a window, or `nil`.
@property(nonatomic, readonly, nullable) UIView* showingView;

// Runs a frame of the app at a refresh of a display, as `haylen::platform::apple::DisplayFrames` asks.
+ (void)refreshFrames:(CADisplayLink*)sender;

@end

NS_ASSUME_NONNULL_END

#endif
