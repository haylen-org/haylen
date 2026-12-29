#include "net/ContractWebSocket.hpp"

#include <functional>
#include <span>
#include <stdexcept>
#include <utility>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::net {

// A service that refuses the connection, such as a browser that refuses the address, reports it as an attempt that failed, so the socket reconnects or closes the way it does for any other failure.
ContractWebSocket::ContractWebSocket(platform::WebSocketsClient service, const std::string& url, const std::vector<std::string>& protocols, Sink sink) {
    std::vector<HaylenString> offered;
    offered.reserve(protocols.size());
    for (const std::string& protocol : protocols) {
        offered.push_back(core::ContractValues::toC(protocol));
    }

    std::function<void(const platform::WebSocketsClient::Event&)> report = [sink](const platform::WebSocketsClient::Event& event) { sink(translate(event)); };
    try {
        connection = service.open(url, offered, core::ContractCallback::make(std::move(report)));
    } catch (const core::ContractError& error) {
        sink({.kind = Event::Kind::Failed, .text = error.what()});
        sink({.kind = Event::Kind::Closed, .code = kAbnormalClosure});
    }
}

ContractWebSocket::~ContractWebSocket() {
    if (connection.isPresent()) {
        connection.release();
    }
}

WebSocketTransport::Event ContractWebSocket::translate(const platform::WebSocketsClient::Event& event) {
    switch (event.kind) {
    case platform::WebSocketsClient::EventKind::Opened:
        return {.kind = Event::Kind::Opened, .text = std::string(event.protocol)};
    case platform::WebSocketsClient::EventKind::Received: {
        const auto* bytes = reinterpret_cast<const char*>(event.data.data());
        const bool binary = event.messageKind == platform::WebSocketConnectionClient::MessageKind::Binary;
        return {.kind = Event::Kind::Received, .text = std::string(bytes, event.data.size()), .binary = binary};
    }
    case platform::WebSocketsClient::EventKind::Failed:
        return {.kind = Event::Kind::Failed, .text = std::string(event.message), .failure = Failure::readCode(event.code)};
    case platform::WebSocketsClient::EventKind::Closed:
        return {.kind = Event::Kind::Closed, .text = std::string(event.message), .code = event.closeCode};
    }

    throw std::invalid_argument("The WebSocket service of the platform reported an event that Haylen does not know.");
}

void ContractWebSocket::send(std::string data, bool binary) {
    const auto kind = binary ? platform::WebSocketConnectionClient::MessageKind::Binary : platform::WebSocketConnectionClient::MessageKind::Text;
    connection.send(std::as_bytes(std::span(data)), kind);
}

void ContractWebSocket::ping(std::string) {
    throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The WebSockets of this platform cannot send ping frames.");
}

// A connection that the service refused has already reported that it closed.
void ContractWebSocket::close(int code, std::string reason) {
    if (connection.isPresent()) {
        connection.close(code, reason);
    }
}

std::size_t ContractWebSocket::getBufferedAmount() const noexcept {
    return connection.isPresent() ? static_cast<std::size_t>(connection.getBufferedAmount()) : 0;
}

} // namespace haylen::net
