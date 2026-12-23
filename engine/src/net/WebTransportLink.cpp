#include "haylen/net/WebTransportLink.hpp"

namespace haylen::net {

void WebTransportLink::disconnect() {
    if (const std::shared_ptr<WebTransport> held = transport.lock()) {
        held->close();
    }

    transport.reset();
}

bool WebTransportLink::isConnected() const noexcept {
    const std::shared_ptr<WebTransport> held = transport.lock();
    return held && held->getState() != WebTransport::State::Closing && held->getState() != WebTransport::State::Closed;
}

} // namespace haylen::net
