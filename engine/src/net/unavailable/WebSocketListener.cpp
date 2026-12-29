#include "net/WebSocketListener.hpp"

#include <string>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"

namespace haylen::net {

// A platform that accepts no connections, such as the page of a browser, opens no listener, so the server never holds connections.
struct WebSocketListener::Connections {};

WebSocketListener::WebSocketListener(core::JobSystem&, const WebSocketServer::Options&, std::weak_ptr<WebSocketServer>) {
    throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "This platform accepts no connections, as the page of a browser does not, so it opens no WebSocket server.");
}

WebSocketListener::~WebSocketListener() = default;

int WebSocketListener::getPort() const noexcept {
    return 0;
}

void WebSocketListener::sendText(std::uint32_t, std::string) {}

void WebSocketListener::sendBinary(std::uint32_t, std::span<const std::byte>) {}

void WebSocketListener::flush() {}

std::uint64_t WebSocketListener::getWaitingBytes(std::uint32_t) const {
    return 0;
}

void WebSocketListener::close(std::uint32_t, int, std::string_view) {}

} // namespace haylen::net
