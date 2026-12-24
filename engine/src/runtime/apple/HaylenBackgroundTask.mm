#import "runtime/apple/HaylenBackgroundTask+Runtime.h"

#if !TARGET_OS_OSX

#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <utility>

#include "haylen/core/BackgroundTasks.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/platform/BoundaryGuard.hpp"
#include "runtime/Player.hpp"

using haylen::core::BackgroundTasks;
using haylen::core::LifetimeSource;
using haylen::platform::BoundaryGuard;
using haylen::platform::Player;

@implementation HaylenBackgroundTask {
    std::mutex mutex;
    std::unique_ptr<LifetimeSource> owner;
    std::uint64_t task;
}

// The finish reaches the block on the frame thread, which is the main thread of a UIKit app.
- (instancetype)initWithName:(NSString*)name seconds:(double)seconds finish:(void (^)(BOOL succeeded))finish {
    self = [super init];
    auto source = std::make_unique<LifetimeSource>();
    void (^finished)(BOOL) = [finish copy];
    // clang-format off
    const std::uint64_t started = BoundaryGuard::run("startBackgroundTask:seconds:finish:", std::uint64_t{0}, [&] {
        BackgroundTasks::Task described{.name = std::string(name.UTF8String), .seconds = static_cast<float>(seconds), .finish = {}};
        if (finished != nil) {
            described.finish = [finished](bool succeeded) { finished(succeeded); };
        }

        return Player::getKernel().getBackgroundTasks().start(std::move(described), source->getLifetime());
    });
    // clang-format on
    if (started == 0) {
        return nil;
    }

    owner = std::move(source);
    task = started;
    return self;
}

- (void)dealloc {
    [self expire];
}

// A task that the app finished already stays finished, since the system may take the time back while the app finishes it.
- (void)expire {
    // clang-format off
    BoundaryGuard::run(__func__, [&] {
        const std::scoped_lock lock(mutex);
        if (owner == nullptr) {
            return;
        }

        Player::getKernel().getBackgroundTasks().expire(task);
        owner.reset();
    });
    // clang-format on
}

@end

#endif
