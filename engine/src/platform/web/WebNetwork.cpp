#include "platform/web/WebNetwork.hpp"

#include "haylen/platform/Event.hpp"
#include "platform/Player.hpp"

namespace haylen::platform {

WebNetwork::WebNetwork() : WebSystemObserver("network") {}

void WebNetwork::report(bool online) {
    Player::postEvent({.type = Event::Type::NetworkChanged, .online = online});
}

} // namespace haylen::platform
