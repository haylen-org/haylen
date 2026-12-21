#import "runtime/apple/TimeZone.hpp"

#import <Foundation/Foundation.h>

#include "runtime/Process.hpp"

namespace haylen::platform::apple {

void TimeZone::observe() {
    report();
    notifications.add(NSNotificationCenter.defaultCenter, NSSystemTimeZoneDidChangeNotification, &TimeZone::report);
}

void TimeZone::stop() {
    notifications.removeAll();
}

// Foundation keeps the time zone it read first until it is reset.
void TimeZone::report() {
    [NSTimeZone resetSystemTimeZone];
    Process::getCurrent().getSystemState().reportTimeZone(NSTimeZone.systemTimeZone.name.UTF8String);
}

} // namespace haylen::platform::apple
