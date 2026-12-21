#pragma once

#import <Foundation/Foundation.h>

#import "haylen/platform/apple/HaylenConnection.h"
#import "haylen/platform/apple/HaylenView.h"
#import "haylen/platform/apple/HaylenViewRequest.h"

NS_ASSUME_NONNULL_BEGIN

// Makes the view that a `nativeView` node asks for, on the main thread, or returns `nil` after it failed the request with the reason.
typedef id<HaylenView> _Nullable (^NS_SWIFT_UI_ACTOR HaylenViewFactory)(HaylenViewRequest* request);

// The native views of a plugin, which the `nativeView` nodes of the GUIs show by the id of the plugin and the name of the view.
NS_SWIFT_UI_ACTOR
@interface HaylenViews : NSObject

- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;

// Adds the view `name`, which the factory makes for every node that names the plugin and `name`, until the connection ends or a later factory of the name replaces it.
- (HaylenConnection*)add:(NSString*)name factory:(HaylenViewFactory)factory NS_SWIFT_NAME(add(_:factory:));

@end

NS_ASSUME_NONNULL_END
