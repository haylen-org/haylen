#pragma once

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

// A cover of the app that a plugin made through `coverApp` of its `HaylenPluginContext`, which halts and mutes the app until `releaseCover`, or until the plugin lets the cover go or the window of the app goes away.
NS_SWIFT_SENDABLE
@interface HaylenCover : NSObject

- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;

// Ends the cover, once, from any thread. Swift calls it `release()`, a name that Objective-C keeps for reference counting.
- (void)releaseCover NS_SWIFT_NAME(release());

@end

NS_ASSUME_NONNULL_END
