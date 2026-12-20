#include "haylen/net/Socket.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <stdexcept>
#include <vector>

#include "haylen/core/JobSystem.hpp"
#include "varn/runtime/Scheduler.h"
#include "varn/socket/SocketTransport.h"

namespace haylen::net {

// What the socket and the callbacks of its connection share, on the thread that polls the event loop. The callbacks hold it, so they never touch the socket, which the app may destroy at any time, and once the connection finished they report nothing. The connection adds its events to `events`, and the socket swaps them into `delivering`, which it keeps between pumps, so neither list allocates again once both have grown.
struct Socket::Connection {
    struct Event {
        enum class Kind : std::uint8_t {
            Opened,
            Received,
            Ended,
            Failed,
            Closed,
        };

        Kind kind = Kind::Opened;
        std::string data{};
    };

    std::string address{};
    std::vector<Event> events{};
    std::vector<Event> delivering{};
    std::shared_ptr<varn::socket::ConnectAttempt> attempt{};
    std::shared_ptr<varn::socket::TcpConnection> socket{};
    std::size_t waiting = 0;
    bool remoteEnded = false;
    bool localEnded = false;
    bool finished = false;
};

const Socket::Options& Socket::kDefaultOptions = *new const Options();

const std::array<std::pair<std::string_view, Socket::State>, 3> Socket::kStateNames{{{"connecting", State::Connecting}, {"open", State::Open}, {"closed", State::Closed}}};

std::string_view Socket::stateName(State value) noexcept {
    return std::ranges::find(kStateNames, value, &std::pair<std::string_view, State>::second)->first;
}

Socket::Socket(core::JobSystem& jobSystem, std::string hostName, int portNumber, Options options) : host(std::move(hostName)), port(portNumber), failureHint(std::move(options.failureHint)), connection(std::make_shared<Connection>()) {
    if (host.empty()) {
        throw std::invalid_argument("A socket needs the name or the address of the host to connect to.");
    }

    if (port < 1 || port > kMaxPort) {
        throw std::invalid_argument(std::format("A socket connects to a port between 1 and 65535, and {} is not one.", port));
    }

    if (!(options.connectTimeout > 0.0F && options.connectTimeout <= kMaxConnectTimeout)) {
        throw std::invalid_argument("A socket needs a connect timeout above 0 and at most 3600 seconds.");
    }

    connection->address = std::format("{}:{}", host, port);
    const int timeoutMs = std::max(1, static_cast<int>(std::ceil(options.connectTimeout * 1000.0F)));

    // clang-format off
    auto connected = [target = connection, withoutDelay = options.noDelay](std::shared_ptr<varn::socket::TcpConnection> socket, const std::string& error) {
        target->attempt.reset();
        if (target->finished) {
            if (socket) {
                socket->close();
            }
            return;
        }

        if (!socket) {
            fail(*target, error);
            return;
        }

        socket->setNoDelay(withoutDelay);
        target->socket = std::move(socket);
        target->events.push_back({.kind = Connection::Event::Kind::Opened});
        receive(target);
    };
    // clang-format on

    varn::runtime::Scheduler& scheduler = jobSystem.getScheduler();
    std::shared_ptr<varn::socket::ConnectAttempt> attempt;
    if (options.tls) {
        attempt = varn::socket::SocketTransport::connectTlsAsync(scheduler, host, port, timeoutMs, options.verify, kMaxQueuedBytes, std::move(connected));
    } else {
        attempt = varn::socket::SocketTransport::connectAsync(scheduler, host, port, timeoutMs, kMaxQueuedBytes, std::move(connected));
    }

    // A connection that settled at once, such as one that the build cannot make, has no attempt left to cancel.
    if (!connection->finished && !connection->socket) {
        connection->attempt = std::move(attempt);
    }
}

Socket::~Socket() {
    finish(*connection);
}

// An empty piece is the end of what the server sends, and the socket closes once both sides ended.
void Socket::receive(const std::shared_ptr<Connection>& target) {
    // clang-format off
    target->socket->receiveAsync(kReadSize, [target](bool ok, std::string data) {
        if (target->finished) {
            return;
        }

        if (!ok) {
            fail(*target, data);
            return;
        }

        if (data.empty()) {
            target->remoteEnded = true;
            target->events.push_back({.kind = Connection::Event::Kind::Ended});
            if (target->localEnded) {
                finish(*target);
            }
            return;
        }

        target->events.push_back({.kind = Connection::Event::Kind::Received, .data = std::move(data)});
        receive(target);
    });
    // clang-format on
}

void Socket::send(std::span<const std::uint8_t> bytes) {
    if (state != State::Open || closeRequested) {
        throw std::logic_error("The socket to \"" + connection->address + "\" is not open.");
    }

    if (connection->localEnded) {
        throw std::logic_error("The socket to \"" + connection->address + "\" ended its sending side and sends nothing more.");
    }

    const std::size_t size = bytes.size();
    connection->waiting += size;
    bufferedAmount += size;
    // clang-format off
    connection->socket->sendAsync(std::string(bytes.begin(), bytes.end()), [target = connection, size](bool ok, const std::string& error) {
        target->waiting -= size;
        if (!ok && !target->finished) {
            fail(*target, error);
        }
    });
    // clang-format on
}

void Socket::shutdownSend() {
    if (state != State::Open || closeRequested) {
        throw std::logic_error("The socket to \"" + connection->address + "\" is not open.");
    }

    if (std::exchange(connection->localEnded, true)) {
        return;
    }

    // clang-format off
    connection->socket->shutdownSendAsync([target = connection](bool ok, const std::string& error) {
        if (target->finished) {
            return;
        }

        if (!ok) {
            fail(*target, error);
            return;
        }

        if (target->remoteEnded) {
            finish(*target);
        }
    });
    // clang-format on
}

// The closed event follows on the next pump, as it does for a connection that ends by itself.
void Socket::close() {
    if (state == State::Closed || closeRequested) {
        return;
    }

    closeRequested = true;
    finish(*connection);
}

void Socket::fail(Connection& target, const std::string& reason) {
    target.events.push_back({.kind = Connection::Event::Kind::Failed, .data = "The connection to \"" + target.address + "\" failed. " + reason});
    finish(target);
}

void Socket::finish(Connection& target) {
    if (std::exchange(target.finished, true)) {
        return;
    }

    if (target.attempt) {
        target.attempt->cancel();
        target.attempt.reset();
    }

    if (target.socket) {
        target.socket->close();
        target.socket.reset();
    }

    target.waiting = 0;
    target.events.push_back({.kind = Connection::Event::Kind::Closed});
}

bool Socket::pump() {
    const State before = state;
    std::vector<Connection::Event>& events = connection->delivering;
    events.swap(connection->events);

    for (const Connection::Event& event : events) {
        switch (event.kind) {
        case Connection::Event::Kind::Opened:
            // A socket that the app closed while it was connecting never opens.
            if (!closeRequested) {
                state = State::Open;
                opened.emit();
            }
            break;
        case Connection::Event::Kind::Received:
            received.emit(std::span(reinterpret_cast<const std::uint8_t*>(event.data.data()), event.data.size()));
            break;
        case Connection::Event::Kind::Ended:
            ended.emit();
            break;
        case Connection::Event::Kind::Failed:
            failed.emit(describeFailure(event.data));
            break;
        case Connection::Event::Kind::Closed:
            state = State::Closed;
            closed.emit();
            dropListeners();
            break;
        }

        if (state == State::Closed) {
            break;
        }
    }

    // The bytes that the connection wrote leave the count only here, so a frame sees the count fall between its pumps and never while its code runs.
    bufferedAmount = connection->waiting;
    const bool delivered = !events.empty() || state != before;
    events.clear();
    return delivered;
}

// The messages of the connection may end without a period, and the hint follows as a sentence of its own.
std::string Socket::describeFailure(const std::string& message) const {
    if (failureHint.empty()) {
        return message;
    }

    return message + (message.ends_with('.') ? " " : ". ") + failureHint;
}

void Socket::detach() noexcept {
    closeRequested = true;
    finish(*connection);
    connection->events.clear();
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
