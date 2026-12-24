#import "runtime/apple/Network.hpp"

#include "haylen/platform/BoundaryGuard.hpp"
#include "haylen/platform/Event.hpp"
#include "runtime/Player.hpp"

namespace haylen::platform::apple {

void Network::observe() {
    monitor = nw_path_monitor_create();
    nw_path_monitor_set_queue(monitor, dispatch_get_main_queue());
    nw_path_monitor_set_update_handler(monitor, ^(nw_path_t path) { BoundaryGuard::run("nw_path_monitor_set_update_handler", [&] { Player::postEvent({.type = Event::Type::NetworkChanged, .online = nw_path_get_status(path) == nw_path_status_satisfied}); }); });
    nw_path_monitor_start(monitor);
}

void Network::stop() {
    nw_path_monitor_cancel(monitor);
    monitor = nil;
}

} // namespace haylen::platform::apple
