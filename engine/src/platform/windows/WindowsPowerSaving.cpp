#include "platform/windows/WindowsPowerSaving.hpp"

#include "platform/Process.hpp"

namespace haylen::platform {

void WindowsPowerSaving::observe() {
    messages->add(*this);
    notification = RegisterPowerSettingNotification(messages->getWindow(), &kPowerSavingStatus, DEVICE_NOTIFY_WINDOW_HANDLE);
    report();
}

void WindowsPowerSaving::stop() {
    if (notification != nullptr) {
        UnregisterPowerSettingNotification(notification);
        notification = nullptr;
    }

    messages->remove(*this);
}

// The status flag of the power status tells whether the battery saver is on.
void WindowsPowerSaving::report() {
    SYSTEM_POWER_STATUS status{};
    if (GetSystemPowerStatus(&status)) {
        Process::getCurrent().getSystemState().reportPowerSaving(status.SystemStatusFlag == kPowerSaverOn);
    }
}

void WindowsPowerSaving::receive(UINT message, WPARAM wParam, LPARAM) {
    if (message == WM_POWERBROADCAST && wParam == PBT_POWERSETTINGCHANGE) {
        report();
    }
}

} // namespace haylen::platform
