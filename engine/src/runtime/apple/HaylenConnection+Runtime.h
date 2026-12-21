#pragma once

#import "haylen/platform/apple/HaylenConnection.h"

NS_ASSUME_NONNULL_BEGIN

// The connection of what a plugin added, which runs the action that removes it once.
@interface HaylenConnection ()

- (instancetype)initWithAction:(void (^)(void))action;

@end

NS_ASSUME_NONNULL_END
