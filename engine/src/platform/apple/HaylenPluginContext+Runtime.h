#pragma once

#import "haylen/platform/apple/HaylenPluginContext.h"

NS_ASSUME_NONNULL_BEGIN

// What the runtime reaches in the context of a plugin beyond its public API.
@interface HaylenPluginContext ()

- (instancetype)initWithIdentifier:(NSString*)identifier parameters:(NSDictionary<NSString*, id>*)parameters;

// Ends the covers that the plugin left open.
- (void)closeCovers;

@end

NS_ASSUME_NONNULL_END
