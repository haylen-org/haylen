#include "runtime/windows/PowerSaving.hpp"

#include "runtime/Process.hpp"

namespace haylen::platform::windows {

void PowerSaving::observe() {
    messages->add(*this);
    notification = RegisterPowerSettingNotification(messages->getWindow(), &kPowerSavingStatus, DEVICE_NOTIFY_WINDOW_HANDLE);
    report();
}

void PowerSaving::stop() {
    if (notification != nullptr) {
        UnregisterPowerSettingNotification(notification);
        notification = nullptr;
    }

    messages->remove(*this);
}

// The status flag of the power status tells whether the battery saver is on.
void PowerSaving::report() {
    SYSTEM_POWER_STATUS status{};
    if (GetSystemPowerStatus(&status)) {
        Process::getCurrent().getSystemState().reportPowerSaving(status.SystemStatusFlag == kPowerSaverOn);
    }
}

void PowerSaving::receive(UINT message, WPARAM wParam, LPARAM) {
    if (message == WM_POWERBROADCAST && wParam == PBT_POWERSETTINGCHANGE) {
        report();
    }
}

} // namespace haylen::platform::windows
