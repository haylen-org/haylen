#import "platform/apple/AppleMemory.hpp"

#if !TARGET_OS_OSX
#import <UIKit/UIKit.h>
#endif

#include "haylen/platform/Event.hpp"
#include "platform/BoundaryGuard.hpp"
#include "platform/Process.hpp"
#include "platform/SystemStateService.hpp"

namespace haylen::platform {

#if TARGET_OS_OSX
// The source runs its handler on the main queue, where the observer stops too, so no handler runs once it cancelled the source.
void AppleMemory::observe() {
    pressure = dispatch_source_create(DISPATCH_SOURCE_TYPE_MEMORYPRESSURE, 0, DISPATCH_MEMORYPRESSURE_WARN | DISPATCH_MEMORYPRESSURE_CRITICAL, dispatch_get_main_queue());
    dispatch_source_set_event_handler(pressure, ^{ BoundaryGuard::run("DISPATCH_SOURCE_TYPE_MEMORYPRESSURE", [this] { warn(); }); });
    dispatch_resume(pressure);
}

void AppleMemory::stop() {
    dispatch_source_cancel(pressure);
    pressure = nil;
}

void AppleMemory::warn() const {
    const bool critical = (dispatch_source_get_data(pressure) & DISPATCH_MEMORYPRESSURE_CRITICAL) != 0;
    Process::getCurrent().getSystemState().reportMemoryWarning(critical ? Event::MemoryLevel::Critical : Event::MemoryLevel::Warning);
}
#else
void AppleMemory::observe() {
    notifications.add(NSNotificationCenter.defaultCenter, UIApplicationDidReceiveMemoryWarningNotification, &AppleMemory::warn);
}

void AppleMemory::stop() {
    notifications.removeAll();
}

void AppleMemory::warn() {
    Process::getCurrent().getSystemState().reportMemoryWarning(Event::MemoryLevel::Warning);
}
#endif

} // namespace haylen::platform
