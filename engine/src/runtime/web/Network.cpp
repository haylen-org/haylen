#include "runtime/web/Network.hpp"

#include "haylen/platform/Event.hpp"
#include "runtime/Player.hpp"

namespace haylen::platform::web {

Network::Network() : SystemObserver("network") {}

void Network::report(bool online) {
    Player::postEvent({.type = Event::Type::NetworkChanged, .online = online});
}

} // namespace haylen::platform::web
