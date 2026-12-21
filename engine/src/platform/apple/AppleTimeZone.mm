#import "platform/apple/AppleTimeZone.hpp"

#import <Foundation/Foundation.h>

#include "platform/Process.hpp"

namespace haylen::platform {

void AppleTimeZone::observe() {
    report();
    notifications.add(NSNotificationCenter.defaultCenter, NSSystemTimeZoneDidChangeNotification, &AppleTimeZone::report);
}

void AppleTimeZone::stop() {
    notifications.removeAll();
}

// Foundation keeps the time zone it read first until it is reset.
void AppleTimeZone::report() {
    [NSTimeZone resetSystemTimeZone];
    Process::getCurrent().getSystemState().reportTimeZone(NSTimeZone.systemTimeZone.name.UTF8String);
}

} // namespace haylen::platform
