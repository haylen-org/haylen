#import "platform/apple/ApplePowerSaving.hpp"

#import <Foundation/Foundation.h>

#include "platform/BoundaryGuard.hpp"
#include "platform/Process.hpp"

namespace haylen::platform {

void ApplePowerSaving::observe() {
    report();
    [NSNotificationCenter.defaultCenter addObserverForName:NSProcessInfoPowerStateDidChangeNotification object:nil queue:NSOperationQueue.mainQueue usingBlock:^(NSNotification* notification) { BoundaryGuard::run(notification.name.UTF8String, [] { report(); }); }];
}

void ApplePowerSaving::report() {
    Process::getCurrent().getSystemState().reportPowerSaving(NSProcessInfo.processInfo.lowPowerModeEnabled == YES);
}

} // namespace haylen::platform
