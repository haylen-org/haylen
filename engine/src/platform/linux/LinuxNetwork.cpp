#include "platform/linux/LinuxNetwork.hpp"

#include "haylen/platform/Event.hpp"
#include "platform/BoundaryGuard.hpp"
#include "platform/Player.hpp"
#include "platform/Process.hpp"
#include "platform/linux/LinuxGlib.hpp"

namespace haylen::platform {

// The default monitor belongs to GIO, so the signal only borrows it.
void LinuxNetwork::observe() {
    void* library = Process::getCurrent().getCapabilities().get<LinuxGlib>().open();
    if (library == nullptr || !signal.load(library) || !LinuxGlib::find(library, getMonitor, "g_network_monitor_get_default") || !LinuxGlib::find(library, isAvailable, "g_network_monitor_get_network_available")) {
        return;
    }

    void* monitor = getMonitor();
    signal.connect(monitor, LinuxSignal::Reference::Borrowed, "network-changed", reinterpret_cast<LinuxSignal::Callback>(&changed), this);
    changed(monitor, isAvailable(monitor), this);
}

void LinuxNetwork::stop() {
    signal.disconnect();
}

void LinuxNetwork::changed(void*, int available, void*) {
    BoundaryGuard::run(__func__, [&] { Player::postEvent({.type = Event::Type::NetworkChanged, .online = available != 0}); });
}

} // namespace haylen::platform
