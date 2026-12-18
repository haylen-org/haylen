#import "platform/apple/AppleTimeZone.hpp"

#import <Foundation/Foundation.h>

#include "platform/BoundaryGuard.hpp"
#include "platform/Process.hpp"

namespace haylen::platform {

void AppleTimeZone::observe() {
    report();
    [NSNotificationCenter.defaultCenter addObserverForName:NSSystemTimeZoneDidChangeNotification object:nil queue:NSOperationQueue.mainQueue usingBlock:^(NSNotification* notification) { BoundaryGuard::run(notification.name.UTF8String, [] { report(); }); }];
}

// Foundation keeps the time zone it read first until it is reset.
void AppleTimeZone::report() {
    [NSTimeZone resetSystemTimeZone];
    Process::getCurrent().getSystemState().reportTimeZone(NSTimeZone.systemTimeZone.name.UTF8String);
}

} // namespace haylen::platform
