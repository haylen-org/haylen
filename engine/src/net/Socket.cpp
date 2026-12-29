#include "haylen/net/Socket.hpp"

#include <format>
#include <stdexcept>
#include <utility>
#include <vector>

#include "haylen/core/FailureList.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/net/Failure.hpp"
#include "net/FailureHint.hpp"
#include "net/SocketTransport.hpp"

namespace haylen::net {

// What the socket and its transport share. The transport adds its events to `events`, and the socket swaps them into `delivering`, which it keeps between pumps, so neither list allocates again once both have grown.
struct Socket::Inbox {
    std::vector<SocketTransport::Event> events{};
    std::vector<SocketTransport::Event> delivering{};
};

const Socket::Options& Socket::kDefaultOptions = *new const Options();

Socket::Socket(core::JobSystem& jobSystem, std::string hostName, int portNumber, Options options) : host(std::move(hostName)), port(portNumber), failureHint(std::move(options.failureHint)), inbox(std::make_shared<Inbox>()) {
    if (host.empty()) {
        throw std::invalid_argument("A socket needs the name or the address of the host to connect to.");
    }

    if (port < 1 || port > kMaxPort) {
        throw std::invalid_argument(std::format("A socket connects to a port between 1 and 65535, and {} is not one.", port));
    }

    if (!(options.connectTimeout > 0.0F && options.connectTimeout <= kMaxConnectTimeout)) {
        throw std::invalid_argument("A socket needs a connect timeout above 0 and at most 3600 seconds.");
    }

    auto sink = [delivery = inbox](SocketTransport::Event event) { delivery->events.push_back(std::move(event)); };
    transport = SocketTransport::open(jobSystem.getScheduler(), options.platformSockets, host, port, options, std::move(sink));
}

Socket::~Socket() = default;

void Socket::requireOpen() const {
    if (state != State::Open || closeRequested) {
        throw Failure::makeError(Failure::Code::NotOpen, std::format("The socket to \"{}:{}\" is not open.", host, port));
    }
}

void Socket::send(std::span<const std::uint8_t> bytes) {
    requireOpen();
    if (sendEnded) {
        throw Failure::makeError(Failure::Code::NotOpen, std::format("The socket to \"{}:{}\" ended its sending side and sends nothing more.", host, port));
    }

    bufferedAmount += bytes.size();
    transport->send(std::string(bytes.begin(), bytes.end()));
}

void Socket::shutdownSend() {
    requireOpen();
    if (std::exchange(sendEnded, true)) {
        return;
    }

    transport->shutdownSend();
}

// The closed event follows on the next pump, as it does for a connection that ends by itself.
void Socket::close() {
    if (state == State::Closed || closeRequested) {
        return;
    }

    closeRequested = true;
    transport->close();
}

bool Socket::pump() {
    const State before = state;
    core::FailureList failures;
    std::vector<SocketTransport::Event>& events = inbox->delivering;
    events.swap(inbox->events);
    if (transport) {
        transport->resume();
    }

    for (const SocketTransport::Event& event : events) {
        switch (event.kind) {
        case SocketTransport::Event::Kind::Opened:
            // A socket that the app closed while it was connecting never opens.
            if (!closeRequested) {
                state = State::Open;
                failures.add(opened.emitCollecting());
            }
            break;
        case SocketTransport::Event::Kind::Received:
            failures.add(received.emitCollecting(std::span(reinterpret_cast<const std::uint8_t*>(event.data.data()), event.data.size())));
            break;
        case SocketTransport::Event::Kind::Ended:
            failures.add(ended.emitCollecting());
            break;
        case SocketTransport::Event::Kind::Failed: {
            const std::string message = std::format("The connection to \"{}:{}\" failed. {}", host, port, event.data);
            failures.add(failed.emitCollecting(Failure{.code = event.failure, .message = FailureHint::append(message, failureHint)}));
            break;
        }
        case SocketTransport::Event::Kind::Closed:
            state = State::Closed;
            failures.add(closed.emitCollecting());
            dropListeners();
            break;
        }

        if (state == State::Closed) {
            break;
        }
    }

    // The bytes that the connection wrote leave the count only here, so a frame sees the count fall between its pumps and never while its code runs.
    bufferedAmount = transport ? transport->getBufferedAmount() : 0;
    const bool delivered = !events.empty() || state != before;
    events.clear();
    failures.raise();
    return delivered;
}

void Socket::flush() {
    if (transport) {
        transport->flush();
    }
}

void Socket::detach() noexcept {
    closeRequested = true;
    transport.reset();
    inbox->events.clear();
    state = State::Closed;
}

void Socket::dropListeners() noexcept {
    opened.clear();
    received.clear();
    failed.clear();
    ended.clear();
    closed.clear();
}

} // namespace haylen::net
