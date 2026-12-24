#import "runtime/apple/HaylenConnection+Runtime.h"

#include "haylen/platform/BoundaryGuard.hpp"

using haylen::platform::BoundaryGuard;

@implementation HaylenConnection {
    void (^action)(void);
}

- (instancetype)initWithAction:(void (^)(void))remove {
    self = [super init];
    action = [remove copy];
    return self;
}

- (BOOL)isConnected {
    @synchronized(self) {
        return action != nil;
    }
}

- (void)disconnect {
    void (^remove)(void) = nil;
    @synchronized(self) {
        remove = action;
        action = nil;
    }

    if (remove != nil) {
        BoundaryGuard::run(__func__, [&] { remove(); });
    }
}

@end
