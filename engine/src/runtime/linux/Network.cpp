#include "runtime/linux/Network.hpp"

#include "haylen/platform/BoundaryGuard.hpp"
#include "haylen/platform/Event.hpp"
#include "runtime/Player.hpp"
#include "runtime/Process.hpp"
#include "runtime/linux/Glib.hpp"

namespace haylen::platform::linux {

// The default monitor belongs to GIO, so the signal only borrows it.
void Network::observe() {
    void* library = Process::getCurrent().getCapabilities().get<Glib>().open();
    if (library == nullptr || !signal.load(library) || !Glib::find(library, getMonitor, "g_network_monitor_get_default") || !Glib::find(library, isAvailable, "g_network_monitor_get_network_available")) {
        return;
    }

    void* monitor = getMonitor();
    signal.connect(monitor, Signal::Reference::Borrowed, "network-changed", reinterpret_cast<Signal::Callback>(&changed), this);
    changed(monitor, isAvailable(monitor), this);
}

void Network::stop() {
    signal.disconnect();
}

void Network::changed(void*, int available, void*) {
    BoundaryGuard::run(__func__, [&] { Player::postEvent({.type = Event::Type::NetworkChanged, .online = available != 0}); });
}

} // namespace haylen::platform::linux
