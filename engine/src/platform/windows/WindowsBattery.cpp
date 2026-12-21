#include "platform/windows/WindowsBattery.hpp"

#include "platform/Process.hpp"
#include "platform/windows/WindowsPowerStatus.hpp"

namespace haylen::platform {

void WindowsBattery::observe() {
    messages->add(*this);
    report();
}

void WindowsBattery::stop() {
    messages->remove(*this);
}

void WindowsBattery::report() {
    SYSTEM_POWER_STATUS status{};
    if (GetSystemPowerStatus(&status)) {
        Process::getCurrent().getSystemState().reportBattery(WindowsPowerStatus::toBattery(status.ACLineStatus, status.BatteryFlag, status.BatteryLifePercent));
    }
}

void WindowsBattery::receive(UINT message, WPARAM wParam, LPARAM) {
    if (message == WM_POWERBROADCAST && wParam == PBT_APMPOWERSTATUSCHANGE) {
        report();
    }
}

} // namespace haylen::platform
