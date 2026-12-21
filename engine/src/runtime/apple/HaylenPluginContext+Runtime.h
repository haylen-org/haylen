#pragma once

#import "haylen/platform/apple/HaylenPluginContext.h"
#import "runtime/apple/HaylenOverlayLayer.h"

#include <memory>

#import "runtime/apple/Bridge.hpp"

NS_ASSUME_NONNULL_BEGIN

// What the runtime reaches in the context of a plugin beyond its public API.
@interface HaylenPluginContext ()

// The views of the overlay of the plugin lie in the overlay layer of the app, and its handlers in the bridge of the process.
- (instancetype)initWithIdentifier:(NSString*)identifier parameters:(NSDictionary<NSString*, id>*)parameters overlayLayer:(HaylenOverlayLayer*)layer bridge:(std::shared_ptr<haylen::platform::apple::Bridge>)bridge;

// Ends the covers that the plugin left open.
- (void)closeCovers;

@end

NS_ASSUME_NONNULL_END
