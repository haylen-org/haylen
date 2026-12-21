#import "runtime/apple/PowerSaving.hpp"

#import <Foundation/Foundation.h>

#include "runtime/Process.hpp"

namespace haylen::platform::apple {

void PowerSaving::observe() {
    report();
    notifications.add(NSNotificationCenter.defaultCenter, NSProcessInfoPowerStateDidChangeNotification, &PowerSaving::report);
}

void PowerSaving::stop() {
    notifications.removeAll();
}

void PowerSaving::report() {
    Process::getCurrent().getSystemState().reportPowerSaving(NSProcessInfo.processInfo.lowPowerModeEnabled == YES);
}

} // namespace haylen::platform::apple
