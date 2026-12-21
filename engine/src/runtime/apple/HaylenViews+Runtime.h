#pragma once

#import "haylen/platform/apple/HaylenViews.h"

NS_ASSUME_NONNULL_BEGIN

// The native views of one plugin, which add their factories to the native views of the runtime under the id of the plugin.
@interface HaylenViews ()

- (instancetype)initWithPlugin:(NSString*)plugin;

@end

NS_ASSUME_NONNULL_END
