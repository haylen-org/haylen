#import "runtime/apple/HaylenEngineHold+Runtime.h"

#if !TARGET_OS_OSX

#include <memory>
#include <mutex>
#include <string>
#include <utility>

#include "haylen/core/EngineHolds.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/platform/BoundaryGuard.hpp"
#include "runtime/Player.hpp"

using haylen::core::LifetimeSource;
using haylen::platform::BoundaryGuard;
using haylen::platform::Player;

@implementation HaylenEngineHold {
    std::mutex mutex;
    std::unique_ptr<LifetimeSource> owner;
}

- (instancetype)initWithReason:(NSString*)reason {
    self = [super init];
    auto source = std::make_unique<LifetimeSource>();
    // clang-format off
    const bool held = BoundaryGuard::run("holdEngine:", false, [&] {
        Player::getKernel().getEngineHolds().hold(std::string(reason.UTF8String), source->getLifetime());
        return true;
    });
    // clang-format on
    if (!held) {
        return nil;
    }

    owner = std::move(source);
    return self;
}

- (void)dealloc {
    [self releaseHold];
}

// The engine reads the end of the hold at its next frame.
- (void)releaseHold {
    // clang-format off
    BoundaryGuard::run(__func__, [&] {
        const std::scoped_lock lock(mutex);
        owner.reset();
    });
    // clang-format on
}

@end

#endif
