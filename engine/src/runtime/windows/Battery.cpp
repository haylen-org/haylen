#include "runtime/windows/Battery.hpp"

#include "runtime/Process.hpp"
#include "runtime/windows/PowerStatus.hpp"

namespace haylen::platform::windows {

void Battery::observe() {
    messages->add(*this);
    report();
}

void Battery::stop() {
    messages->remove(*this);
}

void Battery::report() {
    SYSTEM_POWER_STATUS status{};
    if (GetSystemPowerStatus(&status)) {
        Process::getCurrent().getSystemState().reportBattery(PowerStatus::toBattery(status.ACLineStatus, status.BatteryFlag, status.BatteryLifePercent));
    }
}

void Battery::receive(UINT message, WPARAM wParam, LPARAM) {
    if (message == WM_POWERBROADCAST && wParam == PBT_APMPOWERSTATUSCHANGE) {
        report();
    }
}

} // namespace haylen::platform::windows
