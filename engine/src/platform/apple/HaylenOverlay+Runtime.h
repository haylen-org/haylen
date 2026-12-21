#pragma once

#import "haylen/platform/apple/HaylenOverlay.h"
#import "platform/apple/HaylenOverlayLayer.h"

NS_ASSUME_NONNULL_BEGIN

// The overlay of one plugin, whose views lie in the overlay layer of the app and reserve edges under keys that start with the id of the plugin.
@interface HaylenOverlay ()

- (instancetype)initWithIdentifier:(NSString*)identifier layer:(HaylenOverlayLayer*)layer;

@end

NS_ASSUME_NONNULL_END
