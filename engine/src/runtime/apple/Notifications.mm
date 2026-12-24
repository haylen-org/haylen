#import "runtime/apple/Notifications.hpp"

#include "haylen/platform/BoundaryGuard.hpp"

namespace haylen::platform::apple {

void Notifications::add(NSNotificationCenter* center, NSNotificationName name, std::function<void()> heard) {
    id<NSObject> token = [center addObserverForName:name object:nil queue:NSOperationQueue.mainQueue usingBlock:^(NSNotification* notification) { BoundaryGuard::run(notification.name.UTF8String, heard); }];
    entries.push_back({.center = center, .token = token});
}

void Notifications::removeAll() {
    for (const Entry& entry : entries) {
        [entry.center removeObserver:entry.token];
    }

    entries.clear();
}

} // namespace haylen::platform::apple
