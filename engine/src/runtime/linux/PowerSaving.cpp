#include "runtime/linux/PowerSaving.hpp"

#include "haylen/platform/BoundaryGuard.hpp"
#include "runtime/Process.hpp"
#include "runtime/linux/Glib.hpp"

namespace haylen::platform::linux {

void PowerSaving::observe() {
    void* library = Process::getCurrent().getCapabilities().get<Glib>().open();
    if (library == nullptr || !signal.load(library) || !Glib::find(library, getMonitor, "g_power_profile_monitor_dup_default") || !Glib::find(library, isEnabled, "g_power_profile_monitor_get_power_saver_enabled")) {
        return;
    }

    void* monitor = getMonitor();
    signal.connect(monitor, Signal::Reference::Owned, "notify::power-saver-enabled", reinterpret_cast<Signal::Callback>(&changed), this);
    report(monitor);
}

void PowerSaving::stop() {
    signal.disconnect();
}

void PowerSaving::report(void* monitor) {
    Process::getCurrent().getSystemState().reportPowerSaving(isEnabled(monitor) != 0);
}

void PowerSaving::changed(void* monitor, void*, void* data) {
    BoundaryGuard::run(__func__, [&] { static_cast<PowerSaving*>(data)->report(monitor); });
}

} // namespace haylen::platform::linux
