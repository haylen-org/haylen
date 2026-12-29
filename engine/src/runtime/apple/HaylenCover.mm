#import "runtime/apple/HaylenCover+Runtime.h"

#include <atomic>

#include "haylen/platform/BoundaryGuard.hpp"
#include "runtime/Process.hpp"

using haylen::platform::BoundaryGuard;
using haylen::platform::Process;

@implementation HaylenCover {
    std::atomic<bool> covering;
}

- (instancetype)initCovering {
    self = [super init];
    // clang-format off
    BoundaryGuard::run("coverApp", [&] {
        Process::getCurrent().getNativeOverlays().coverApp();
        covering = true;
    });
    // clang-format on
    return self;
}

- (void)dealloc {
    [self releaseCover];
}

- (void)releaseCover {
    if (covering.exchange(false)) {
        BoundaryGuard::run(__func__, [] { Process::getCurrent().getNativeOverlays().uncoverApp(); });
    }
}

@end
