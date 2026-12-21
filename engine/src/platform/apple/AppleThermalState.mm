#import "platform/apple/AppleThermalState.hpp"

#import <Foundation/Foundation.h>

#include "haylen/platform/ThermalState.hpp"
#include "platform/Process.hpp"

namespace haylen::platform {

void AppleThermalState::observe() {
    report();
    notifications.add(NSNotificationCenter.defaultCenter, NSProcessInfoThermalStateDidChangeNotification, &AppleThermalState::report);
}

void AppleThermalState::stop() {
    notifications.removeAll();
}

void AppleThermalState::report() {
    ThermalState state = ThermalState::Unknown;
    switch (NSProcessInfo.processInfo.thermalState) {
    case NSProcessInfoThermalStateNominal:
        state = ThermalState::Nominal;
        break;
    case NSProcessInfoThermalStateFair:
        state = ThermalState::Fair;
        break;
    case NSProcessInfoThermalStateSerious:
        state = ThermalState::Serious;
        break;
    case NSProcessInfoThermalStateCritical:
        state = ThermalState::Critical;
        break;
    }

    Process::getCurrent().getSystemState().reportThermalState(state);
}

} // namespace haylen::platform
