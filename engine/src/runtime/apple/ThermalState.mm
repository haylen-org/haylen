#import "runtime/apple/ThermalState.hpp"

#import <Foundation/Foundation.h>

#include "haylen/platform/ThermalState.hpp"
#include "runtime/Process.hpp"

namespace haylen::platform::apple {

void ThermalState::observe() {
    report();
    notifications.add(NSNotificationCenter.defaultCenter, NSProcessInfoThermalStateDidChangeNotification, &ThermalState::report);
}

void ThermalState::stop() {
    notifications.removeAll();
}

void ThermalState::report() {
    platform::ThermalState state = platform::ThermalState::Unknown;
    switch (NSProcessInfo.processInfo.thermalState) {
    case NSProcessInfoThermalStateNominal:
        state = platform::ThermalState::Nominal;
        break;
    case NSProcessInfoThermalStateFair:
        state = platform::ThermalState::Fair;
        break;
    case NSProcessInfoThermalStateSerious:
        state = platform::ThermalState::Serious;
        break;
    case NSProcessInfoThermalStateCritical:
        state = platform::ThermalState::Critical;
        break;
    }

    Process::getCurrent().getSystemState().reportThermalState(state);
}

} // namespace haylen::platform::apple
