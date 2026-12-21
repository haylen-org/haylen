#pragma once

#import "haylen/platform/apple/HaylenBackgroundTask.h"

#if !TARGET_OS_OSX

NS_ASSUME_NONNULL_BEGIN

// The background task that `HaylenPluginContext` starts for a plugin.
@interface HaylenBackgroundTask ()

// Starts the task in the kernel of the process, which holds the engine for it, or answers `nil` and logs why for an empty name, seconds that are not positive or a finish without a block.
- (nullable instancetype)initWithName:(NSString*)name seconds:(double)seconds finish:(void (^)(BOOL succeeded))finish;

@end

NS_ASSUME_NONNULL_END

#endif
