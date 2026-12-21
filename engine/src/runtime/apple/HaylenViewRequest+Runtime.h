#pragma once

#import "haylen/platform/apple/HaylenViewRequest.h"

#include <cstdint>

NS_ASSUME_NONNULL_BEGIN

@class HaylenNativeViewHost;

// The request that the host of a native view hands the factory of its plugin, which talks back to the node through the host until the host lets it go.
@interface HaylenViewRequest ()

- (instancetype)initWithHost:(HaylenNativeViewHost*)host viewId:(std::uint64_t)viewId params:(NSDictionary<NSString*, id>*)params mode:(NSString*)mode interaction:(NSString*)interaction focusable:(BOOL)focusable;

// Ends the request, so every later call of the view does nothing.
- (void)detach;

@end

NS_ASSUME_NONNULL_END
