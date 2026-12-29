#pragma once

#include <TargetConditionals.h>

#import <Foundation/Foundation.h>

#if TARGET_OS_OSX
#import <AppKit/AppKit.h>
#else
#import <UIKit/UIKit.h>
#endif

NS_ASSUME_NONNULL_BEGIN

// A native view of a plugin that a `nativeView` node of a GUI shows, which the factory of the plugin makes for every node that names it. The runtime calls it on the main thread. A view of the `layered` mode gives its view, which the runtime sizes to the node and places, clips, fades and transforms with it, and a view of the `stream` mode draws its frames into a video stream of the plugin instead and takes the input that the node takes over its picture.
NS_SWIFT_UI_ACTOR
@protocol HaylenView <NSObject>

@optional

// The view of the `layered` mode, which the runtime holds while the node lives.
#if TARGET_OS_OSX
@property(nonatomic, readonly) NSView* view;
#else
@property(nonatomic, readonly) UIView* view;
#endif

// Takes the parameters that the node holds now, every time the app changes them. A view that leaves it out fails then, so its node hears `fail`, since the app changed something that the view cannot show.
- (void)setParams:(NSDictionary<NSString*, id>*)params NS_SWIFT_NAME(setParams(_:));

// Takes the focus of the keyboard at the first control of the view for `first`, or at its last control for `last`. Without it, the runtime moves the focus of the system into the view, which gives it to the control that the view prefers.
- (void)focus:(NSString*)entry NS_SWIFT_NAME(focus(_:));

// Hears that the view hides or shows again, such as when its node scrolls out of sight.
- (void)setVisible:(BOOL)visible NS_SWIFT_NAME(setVisible(_:));

// In the `stream` mode, takes a pointer that the node takes over the picture of the view, as `phase`, `device`, `id`, `x`, `y`, `button`, `scrollX`, `scrollY`, `precise`, `shift`, `control`, `alt` and `super`, with positions in framebuffer pixels from the top left of the view.
- (void)pointer:(NSDictionary<NSString*, id>*)event NS_SWIFT_NAME(pointer(_:));

// In the `stream` mode, takes a key that the node takes while it holds the focus, as `key`, `down`, `repeat`, `shift`, `control`, `alt` and `super`.
- (void)key:(NSDictionary<NSString*, id>*)event NS_SWIFT_NAME(key(_:));

// In the `stream` mode, takes the text that a key typed while the node holds the focus.
- (void)text:(NSString*)text NS_SWIFT_NAME(text(_:));

// Ends the view, once its node left the GUI. It keeps this name in Swift too, since a class of Swift cannot write a method `release()`, a name that Objective-C keeps for reference counting.
- (void)releaseView NS_SWIFT_NAME(releaseView());

@end

NS_ASSUME_NONNULL_END
