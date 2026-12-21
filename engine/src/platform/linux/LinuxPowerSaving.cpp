#include "platform/linux/LinuxPowerSaving.hpp"

#include "platform/BoundaryGuard.hpp"
#include "platform/Process.hpp"
#include "platform/linux/LinuxGlib.hpp"

namespace haylen::platform {

void LinuxPowerSaving::observe() {
    void* library = Process::getCurrent().getCapabilities().get<LinuxGlib>().open();
    if (library == nullptr || !signal.load(library) || !LinuxGlib::find(library, getMonitor, "g_power_profile_monitor_dup_default") || !LinuxGlib::find(library, isEnabled, "g_power_profile_monitor_get_power_saver_enabled")) {
        return;
    }

    void* monitor = getMonitor();
    signal.connect(monitor, LinuxSignal::Reference::Owned, "notify::power-saver-enabled", reinterpret_cast<LinuxSignal::Callback>(&changed), this);
    report(monitor);
}

void LinuxPowerSaving::stop() {
    signal.disconnect();
}

void LinuxPowerSaving::report(void* monitor) {
    Process::getCurrent().getSystemState().reportPowerSaving(isEnabled(monitor) != 0);
}

void LinuxPowerSaving::changed(void* monitor, void*, void* data) {
    BoundaryGuard::run(__func__, [&] { static_cast<LinuxPowerSaving*>(data)->report(monitor); });
}

} // namespace haylen::platform
