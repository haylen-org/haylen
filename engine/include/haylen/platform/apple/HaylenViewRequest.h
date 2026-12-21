#pragma once

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

// What a `nativeView` node asks the factory of a plugin for, and how the view talks back to the node. The view keeps the request while it lives, and every call after the node let the view go does nothing.
NS_SWIFT_UI_ACTOR
@interface HaylenViewRequest : NSObject

// The number of the view, which the calls of the bridge to the plugin name it by in `view`.
@property(nonatomic, readonly) uint64_t viewId NS_SWIFT_NAME(id);
@property(nonatomic, readonly, copy) NSDictionary<NSString*, id>* params;

// How the GUI shows the view: `layered` or `stream`.
@property(nonatomic, readonly, copy) NSString* mode;

// Who takes the pointer over the view: `cooperative`, `nativeFirst` or `none`.
@property(nonatomic, readonly, copy) NSString* interaction;
@property(nonatomic, readonly, getter=isFocusable) BOOL focusable;

- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;

// Sends the event `event` of the plugin with the JSON of `data`, any value `NSJSONSerialization` accepts or `nil`, which the app hears on the node as `nativeEvent`.
- (void)send:(NSString*)event data:(nullable id)data NS_SWIFT_NAME(send(_:data:));

// Tells the size in points that the content of the view prefers, which a node that fits its content takes.
- (void)setPreferredSize:(CGSize)size NS_SWIFT_NAME(setPreferredSize(_:));

// In the `stream` mode, names the video stream of the plugin, which `openVideoStream:options:` of its context opened, whose frames the node draws, and shows the view.
- (void)showStream:(NSString*)name NS_SWIFT_NAME(showStream(_:));

// Fails the view with the sentence that says why, so the node shows its placeholder.
- (void)fail:(NSString*)message NS_SWIFT_NAME(fail(_:));

@end

NS_ASSUME_NONNULL_END
