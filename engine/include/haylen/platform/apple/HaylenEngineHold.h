#pragma once

#include <TargetConditionals.h>

#if !TARGET_OS_OSX

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

// A hold of the engine that a plugin made through `holdEngine:` of its `HaylenPluginContext`, which keeps the app running without a window until `releaseHold`, or until the plugin lets the hold go.
NS_SWIFT_SENDABLE
@interface HaylenEngineHold : NSObject

- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;

// Lets the engine go, once, from any thread. Swift calls it `release()`, a name that Objective-C keeps for reference counting.
- (void)releaseHold NS_SWIFT_NAME(release());

@end

NS_ASSUME_NONNULL_END

#endif
