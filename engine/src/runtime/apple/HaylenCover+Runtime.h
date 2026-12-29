#pragma once

#import "haylen/platform/apple/HaylenCover.h"

NS_ASSUME_NONNULL_BEGIN

// The cover of the app that `HaylenPluginContext` makes for a plugin.
@interface HaylenCover ()

// Covers the app from now on.
- (instancetype)initCovering;

@end

NS_ASSUME_NONNULL_END
