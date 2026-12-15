#pragma once

#import "haylen/platform/apple/HaylenEngineHold.h"

#if !TARGET_OS_OSX

NS_ASSUME_NONNULL_BEGIN

// The hold of the engine that `HaylenPluginContext` makes for a plugin.
@interface HaylenEngineHold ()

// Holds the engine for the reason, which starts the app without a window when no scene of its window started it yet, or answers `nil` and logs why for an empty reason.
- (nullable instancetype)initWithReason:(NSString*)reason;

@end

NS_ASSUME_NONNULL_END

#endif
