#include "net/ContractSocket.hpp"

#include <functional>
#include <span>
#include <stdexcept>
#include <utility>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"

namespace haylen::net {

// A service that refuses the connection, such as one that cannot resolve the host, reports it as an attempt that failed, so the socket closes the way it does for any other failure.
ContractSocket::ContractSocket(platform::SocketsClient service, const std::string& host, int port, const Socket::Options& options, Sink events) : sink(std::move(events)) {
    std::function<void(const platform::SocketsClient::Event&)> report = [delivery = sink](const platform::SocketsClient::Event& event) { delivery(translate(event)); };
    const platform::SocketsClient::Options opening{.security = toSecurity(options.security), .connectTimeout = options.connectTimeout, .noDelay = options.noDelay, .next = nullptr};
    try {
        connection = service.connect(host, port, opening, core::ContractCallback::make(std::move(report)));
    } catch (const core::ContractError& error) {
        sink({.kind = Event::Kind::Failed, .data = error.what()});
        sink({.kind = Event::Kind::Closed});
    }
}

ContractSocket::~ContractSocket() {
    if (connection.isPresent()) {
        connection.release();
    }
}

SocketTransport::Event ContractSocket::translate(const platform::SocketsClient::Event& event) {
    switch (event.kind) {
    case platform::SocketsClient::EventKind::Opened:
        return {.kind = Event::Kind::Opened};
    case platform::SocketsClient::EventKind::Received:
        return {.kind = Event::Kind::Received, .data = std::string(reinterpret_cast<const char*>(event.data.data()), event.data.size())};
    case platform::SocketsClient::EventKind::Ended:
        return {.kind = Event::Kind::Ended};
    case platform::SocketsClient::EventKind::Failed:
        return {.kind = Event::Kind::Failed, .data = std::string(event.message), .failure = Failure::readCode(event.code)};
    case platform::SocketsClient::EventKind::Closed:
        return {.kind = Event::Kind::Closed};
    }

    throw std::invalid_argument("The socket service of the platform reported an event that Haylen does not know.");
}

platform::SocketsClient::Security ContractSocket::toSecurity(Socket::Security security) {
    switch (security) {
    case Socket::Security::Plain:
        return platform::SocketsClient::Security::Plain;
    case Socket::Security::Tls:
        return platform::SocketsClient::Security::Tls;
    case Socket::Security::TlsUnverified:
        return platform::SocketsClient::Security::TlsUnverified;
    }

    throw std::invalid_argument("A socket asked for a security that Haylen does not know.");
}

void ContractSocket::send(std::string bytes) {
    try {
        connection.send(std::as_bytes(std::span(bytes)));
    } catch (const core::ContractError& error) {
        refuse(error.what());
    }
}

void ContractSocket::shutdownSend() {
    try {
        connection.shutdownSend();
    } catch (const core::ContractError& error) {
        refuse(error.what());
    }
}

// A connection that the service refused has already reported that it closed.
void ContractSocket::close() {
    if (connection.isPresent()) {
        connection.close();
    }
}

std::size_t ContractSocket::getBufferedAmount() const noexcept {
    return connection.isPresent() ? static_cast<std::size_t>(connection.getBufferedAmount()) : 0;
}

void ContractSocket::refuse(const std::string& reason) {
    sink({.kind = Event::Kind::Failed, .data = reason});
    connection.close();
}

} // namespace haylen::net
