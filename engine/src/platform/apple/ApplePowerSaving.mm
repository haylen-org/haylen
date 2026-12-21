#import "platform/apple/ApplePowerSaving.hpp"

#import <Foundation/Foundation.h>

#include "platform/Process.hpp"

namespace haylen::platform {

void ApplePowerSaving::observe() {
    report();
    notifications.add(NSNotificationCenter.defaultCenter, NSProcessInfoPowerStateDidChangeNotification, &ApplePowerSaving::report);
}

void ApplePowerSaving::stop() {
    notifications.removeAll();
}

void ApplePowerSaving::report() {
    Process::getCurrent().getSystemState().reportPowerSaving(NSProcessInfo.processInfo.lowPowerModeEnabled == YES);
}

} // namespace haylen::platform
