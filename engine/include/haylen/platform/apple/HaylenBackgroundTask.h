#pragma once

#include <TargetConditionals.h>

#if !TARGET_OS_OSX

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

// A task that the system runs the app for in the background, which a plugin starts through `startBackgroundTask:seconds:finish:` of its `HaylenPluginContext` once the system wakes the app for it, such as from the launch handler of a `BGTaskScheduler` task. It holds the engine until the app finishes it, its seconds pass or the plugin expires it, and ends as expired once the plugin lets it go.
NS_SWIFT_SENDABLE
@interface HaylenBackgroundTask : NSObject

- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;

// Ends the task because the system took its time back, such as from the `expirationHandler` of a `BGTask`, once, from any thread. The app hears that the task expired, and the finish of the task does not run, since the system ended it.
- (void)expire;

@end

NS_ASSUME_NONNULL_END

#endif
