#import "runtime/apple/Battery.hpp"

#import <Foundation/Foundation.h>

#if TARGET_OS_OSX || TARGET_OS_MACCATALYST
#import <IOKit/ps/IOPSKeys.h>
#import <IOKit/ps/IOPowerSources.h>
#elif TARGET_OS_IOS || TARGET_OS_VISION
#import <UIKit/UIKit.h>
#endif

#include "haylen/platform/BoundaryGuard.hpp"
#include "runtime/Process.hpp"

namespace haylen::platform::apple {

#if TARGET_OS_OSX || TARGET_OS_MACCATALYST
void Battery::observe() {
    Process::getCurrent().getSystemState().reportBattery(readPowerSources());

    // A Mac that reports no power sources gives no source of their changes either, and its battery stays as it was read.
    source = IOPSNotificationCreateRunLoopSource(&powerSourcesChanged, nullptr);
    if (source != nullptr) {
        CFRunLoopAddSource(CFRunLoopGetMain(), source, kCFRunLoopDefaultMode);
    }
}

void Battery::stop() {
    if (source == nullptr) {
        return;
    }

    CFRunLoopRemoveSource(CFRunLoopGetMain(), source, kCFRunLoopDefaultMode);
    CFRelease(source);
    source = nullptr;
}

void Battery::powerSourcesChanged(void*) {
    BoundaryGuard::run(__func__, [&] { Process::getCurrent().getSystemState().reportBattery(readPowerSources()); });
}

// A Mac on mains power that holds its battery below full, as optimized charging does, neither charges nor discharges, which counts as full. IOKit gives no information on a Mac whose power sources it cannot read, which counts as no battery.
platform::Battery Battery::readPowerSources() {
    platform::Battery battery{.state = platform::Battery::State::None};
    CFTypeRef info = IOPSCopyPowerSourcesInfo();
    if (info == nullptr) {
        return battery;
    }

    CFArrayRef sources = IOPSCopyPowerSourcesList(info);
    if (sources == nullptr) {
        CFRelease(info);
        return battery;
    }

    for (CFIndex index = 0; index < CFArrayGetCount(sources); ++index) {
        NSDictionary* values = (__bridge NSDictionary*)IOPSGetPowerSourceDescription(info, CFArrayGetValueAtIndex(sources, index));
        if (![values[@kIOPSTypeKey] isEqualToString:@kIOPSInternalBatteryType]) {
            continue;
        }

        const double current = [values[@kIOPSCurrentCapacityKey] doubleValue];
        const double maximum = [values[@kIOPSMaxCapacityKey] doubleValue];
        const bool external = [values[@kIOPSPowerSourceStateKey] isEqualToString:@kIOPSACPowerValue];
        battery.charging = [values[@kIOPSIsChargingKey] boolValue];
        if (maximum > 0.0) {
            battery.level = static_cast<float>(current / maximum);
        }

        if (battery.charging) {
            battery.state = platform::Battery::State::Charging;
        } else {
            battery.state = external ? platform::Battery::State::Full : platform::Battery::State::Discharging;
        }

        break;
    }

    CFRelease(sources);
    CFRelease(info);
    return battery;
}
#elif TARGET_OS_IOS || TARGET_OS_VISION
// The class `UIDevice` reports the level in steps of 5 percent and posts its notifications about once a minute.
void Battery::observe() {
    UIDevice.currentDevice.batteryMonitoringEnabled = YES;
    report();
    for (NSNotificationName name in @[ UIDeviceBatteryLevelDidChangeNotification, UIDeviceBatteryStateDidChangeNotification ]) {
        notifications.add(NSNotificationCenter.defaultCenter, name, &Battery::report);
    }
}

void Battery::stop() {
    notifications.removeAll();
    UIDevice.currentDevice.batteryMonitoringEnabled = NO;
}

void Battery::report() {
    Process::getCurrent().getSystemState().reportBattery(readDevice());
}

platform::Battery Battery::readDevice() {
    UIDevice* device = UIDevice.currentDevice;
    platform::Battery battery;
    if (device.batteryLevel >= 0.0F) {
        battery.level = device.batteryLevel;
    }

    switch (device.batteryState) {
    case UIDeviceBatteryStateUnknown:
        battery.state = platform::Battery::State::Unknown;
        break;
    case UIDeviceBatteryStateUnplugged:
        battery.state = platform::Battery::State::Discharging;
        break;
    case UIDeviceBatteryStateCharging:
        battery.state = platform::Battery::State::Charging;
        battery.charging = true;
        break;
    case UIDeviceBatteryStateFull:
        battery.state = platform::Battery::State::Full;
        break;
    }

    return battery;
}
#else
void Battery::observe() {
    Process::getCurrent().getSystemState().reportBattery({.state = platform::Battery::State::None});
}

void Battery::stop() {}
#endif

} // namespace haylen::platform::apple
