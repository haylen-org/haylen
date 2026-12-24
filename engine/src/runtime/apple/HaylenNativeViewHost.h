#pragma once

#include <TargetConditionals.h>

#if TARGET_OS_OSX
#import <AppKit/AppKit.h>
#else
#import <UIKit/UIKit.h>
#endif

#include <cstdint>

#include "haylen/contract/HaylenContract.h"
#include "haylen/platform/NativeViewClient.hpp"
#include "haylen/platform/NativeViewsClient.hpp"
#import "haylen/platform/apple/HaylenViews.h"

NS_ASSUME_NONNULL_BEGIN

@class HaylenNativeViewsLayer;

// The place of one native view in the window: a view that clips its content to the part of the window that the view shows and fades it, which holds the view of the plugin inside a view that takes the transform and the rounded corners of the node. It hands the pointer over the touch regions to the app, hands a `cooperative` drag along an axis that the GUI drags to the app, moves the focus of the system into and out of the view of the plugin, and reports what happens to the view through the callback of the engine.
#if TARGET_OS_OSX
@interface HaylenNativeViewHost : NSView
#else
@interface HaylenNativeViewHost : UIView
#endif

@property(nonatomic, readonly) std::uint64_t viewId;
@property(nonatomic, readonly) BOOL dragsHorizontally;
@property(nonatomic, readonly) BOOL dragsVertically;
#if !TARGET_OS_OSX

// The view of the app under the native views, which takes the fingers that a `cooperative` view hands over.
@property(nonatomic, readonly, nullable) UIView* content;
#endif

- (instancetype)initWithOptions:(const haylen::platform::NativeViewsClient::Options&)options events:(HaylenCallback)events layer:(HaylenNativeViewsLayer*)layer;

// Asks the factory of the plugin for the view on the main queue after the call that made the host returned, so the engine hears every answer through the events.
- (void)startWithFactory:(nullable HaylenViewFactory)factory plugin:(NSString*)plugin name:(NSString*)name;

- (void)place:(const haylen::platform::NativeViewClient::Frame&)frame;
// The framebuffer pixels in each point of the window that shows the view, which on another display is not the one of the app.
- (CGFloat)pixelsPerPoint;
- (void)setParams:(NSDictionary<NSString*, id>*)params;
- (void)pointer:(NSDictionary<NSString*, id>*)event;
- (void)key:(NSDictionary<NSString*, id>*)event;
- (void)text:(NSString*)text;
- (void)focus:(haylen::platform::NativeViewClient::FocusEntry)entry;
- (void)blur;

// Fails the view with the sentence that says why, so its node shows its placeholder.
- (void)fail:(NSString*)message;

// Hands the engine what happened to the view, unless the node let the view go. The callback throws again what the engine threw.
- (void)report:(const haylen::platform::NativeViewsClient::Event&)event;

// Lets the view of the plugin go and leaves the window, without reporting anything more.
- (void)close;

// Lets the view of the plugin go as the window of its output closes, and fails the view, which keeps the host until its node releases it.
- (void)closeWithOutput;

#if TARGET_OS_OSX
// Tells the engine that Shift and Tab left the view of the plugin through the sentinel before it, or Tab through the one after it, and gives the keyboard back to the view of the app.
- (void)leaveFocusForward:(BOOL)forward;
#endif

@end

NS_ASSUME_NONNULL_END
