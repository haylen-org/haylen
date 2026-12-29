#include "haylen/net/UdpSocket.hpp"

#include <format>
#include <stdexcept>
#include <utility>
#include <vector>

#include "haylen/core/FailureList.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/net/Failure.hpp"
#include "net/FailureHint.hpp"
#include "net/SocketFailure.hpp"
#include "varn/runtime/Scheduler.h"
#include "varn/socket/SocketTransport.h"

namespace haylen::net {

// What the socket and the callbacks of its binding share, on the thread that polls the event loop. The callbacks hold it, so they never touch the socket, which the app may destroy at any time, and once the binding finished they report nothing. The binding adds its events to `events`, and the socket swaps them into `delivering`, which it keeps between pumps, so neither list allocates again once both have grown.
struct UdpSocket::Binding {
    struct Event {
        enum class Kind : std::uint8_t {
            Opened,
            Received,
            Failed,
            Closed,
        };

        Kind kind = Kind::Opened;
        std::string data{};
        std::string host{};
        int port = 0;
        Failure::Code failure = Failure::Code::Failed;
    };

    std::string address{};
    std::vector<Event> events{};
    std::vector<Event> delivering{};
    std::shared_ptr<varn::socket::UdpSocket> socket{};
    std::size_t waiting = 0;
    std::size_t held = 0;
    int port = 0;
    bool paused = false;
    bool closing = false;
    bool finished = false;
};

const UdpSocket::Options& UdpSocket::kDefaultOptions = *new const Options();

UdpSocket::UdpSocket(core::JobSystem& jobSystem, Options options) : host(std::move(options.host)), failureHint(std::move(options.failureHint)), binding(std::make_shared<Binding>()) {
    if (host.empty()) {
        throw std::invalid_argument("A UDP socket needs the address to bind in \"host\", such as \"0.0.0.0\" for every network of the machine.");
    }

    if (options.port < 0 || options.port > kMaxPort) {
        throw std::invalid_argument(std::format("A UDP socket binds a port from 0 to 65535, where 0 lets the system pick one, and {} is not one.", options.port));
    }

    if (options.receiveBuffer && (*options.receiveBuffer == 0 || *options.receiveBuffer > kMaxReceiveBuffer)) {
        throw std::invalid_argument(std::format("A UDP socket asks for a receive buffer from 1 to {} bytes, not {}. Leave it out for the size that the system picks.", kMaxReceiveBuffer, *options.receiveBuffer));
    }

    binding->address = std::format("{}:{}", host, options.port);

    // clang-format off
    auto bound = [target = binding, broadcast = options.broadcast, receiveBuffer = options.receiveBuffer](std::shared_ptr<varn::socket::UdpSocket> socket, const varn::socket::Error& error) {
        if (target->finished) {
            if (socket) {
                socket->close();
            }
            return;
        }

        if (!socket) {
            fail(*target, error.message, SocketFailure::toCode(error.code));
            finish(*target);
            return;
        }

        target->socket = std::move(socket);
        try {
            if (broadcast) {
                target->socket->setBroadcast(true);
            }

            if (receiveBuffer) {
                target->socket->setReceiveBuffer(static_cast<int>(*receiveBuffer));
            }
        } catch (const std::runtime_error& refused) {
            fail(*target, refused.what());
            finish(*target);
            return;
        }

        target->port = target->socket->endpoint().port.value_or(0);
        target->events.push_back({.kind = Binding::Event::Kind::Opened});
        receive(target);
    };
    // clang-format on

    varn::socket::SocketTransport::bindUdpAsync(jobSystem.getScheduler(), host, options.port, kMaxQueuedBytes, std::move(bound));
}

// A socket that the app closed before lets the datagrams it sent leave, since its binding holds the socket of the event loop until they did.
UdpSocket::~UdpSocket() {
    if (!binding->closing) {
        finish(*binding);
    }
}

// A failed read leaves the socket unable to receive, so it ends the socket, while a failed send ends only its datagram. A socket that nobody pumps, such as one of a minimized window, stops reading once it holds its bound, and the system drops the datagrams after them, as the network would. A datagram from the port 0 has no sender that an answer reaches, so it never arrives.
void UdpSocket::receive(const std::shared_ptr<Binding>& target) {
    // clang-format off
    target->socket->receiveManyAsync(kReadBatch, kReadSize, [target](bool ok, std::vector<varn::socket::UdpDatagram> datagrams, const varn::socket::Error& error) {
        if (target->finished) {
            return;
        }

        if (!ok) {
            fail(*target, error.message, SocketFailure::toCode(error.code));
            finish(*target);
            return;
        }

        for (varn::socket::UdpDatagram& datagram : datagrams) {
            if (datagram.port == 0) {
                continue;
            }

            target->held += datagram.data.size() + sizeof(Binding::Event);
            target->events.push_back({.kind = Binding::Event::Kind::Received, .data = std::move(datagram.data), .host = std::move(datagram.host), .port = datagram.port});
        }

        target->paused = target->held >= kMaxHeldBytes;
        if (!target->paused) {
            receive(target);
        }
    });
    // clang-format on
}

// A socket that ended in this turn of the event loop sends nothing, and its closed event is on its way to the next pump, until which it still counts as open.
void UdpSocket::send(std::string_view toHost, int toPort, std::span<const std::uint8_t> bytes) {
    if (state != State::Open || closeRequested) {
        throw Failure::makeError(Failure::Code::NotOpen, "The UDP socket on \"" + binding->address + "\" is not open.");
    }

    if (toHost.empty()) {
        throw std::invalid_argument("A UDP socket sends to the name or the address of a host, and it was given none.");
    }

    if (toPort < 1 || toPort > kMaxPort) {
        throw std::invalid_argument(std::format("A UDP socket sends to a port from 1 to 65535, and {} is not one.", toPort));
    }

    if (bytes.size() > kMaxDatagramSize) {
        throw Failure::makeError(Failure::Code::TooLarge, std::format("A datagram carries at most 65507 bytes, and {} bytes do not fit in one.", bytes.size()));
    }

    if (binding->finished) {
        return;
    }

    const std::size_t size = bytes.size();
    binding->waiting += size;
    bufferedAmount += size;
    // clang-format off
    binding->socket->sendToAsync(std::string(toHost), toPort, std::string(bytes.begin(), bytes.end()), [target = binding, size](bool ok, const varn::socket::Error& error) {
        if (target->finished) {
            return;
        }

        target->waiting -= size;
        if (!ok) {
            fail(*target, error.message, SocketFailure::toCode(error.code));
        }

        if (target->closing && target->waiting == 0) {
            finish(*target);
        }
    });
    // clang-format on
}

// The closed event follows on the pump after the datagrams sent before the call left, as it does for a socket that ends by itself.
void UdpSocket::close() {
    if (state == State::Closed || closeRequested) {
        return;
    }

    closeRequested = true;
    binding->closing = true;
    if (binding->waiting == 0) {
        finish(*binding);
    }
}

void UdpSocket::flush() {
    if (binding->socket) {
        binding->socket->flush();
    }
}

void UdpSocket::fail(Binding& target, const std::string& reason, Failure::Code code) {
    target.events.push_back({.kind = Binding::Event::Kind::Failed, .data = "The UDP socket on \"" + target.address + "\" failed. " + reason, .failure = code});
}

void UdpSocket::finish(Binding& target) {
    if (std::exchange(target.finished, true)) {
        return;
    }

    if (target.socket) {
        target.socket->close();
        target.socket.reset();
    }

    target.waiting = 0;
    target.events.push_back({.kind = Binding::Event::Kind::Closed});
}

bool UdpSocket::pump() {
    const State before = state;
    core::FailureList failures;
    std::vector<Binding::Event>& events = binding->delivering;
    events.swap(binding->events);
    binding->held = 0;
    if (std::exchange(binding->paused, false) && !binding->finished) {
        receive(binding);
    }

    for (const Binding::Event& event : events) {
        switch (event.kind) {
        case Binding::Event::Kind::Opened:
            // A socket that the app closed while it was binding never opens.
            if (!closeRequested) {
                state = State::Open;
                port = binding->port;
                failures.add(opened.emitCollecting());
            }
            break;
        case Binding::Event::Kind::Received:
            failures.add(received.emitCollecting(std::span(reinterpret_cast<const std::uint8_t*>(event.data.data()), event.data.size()), event.host, event.port));
            break;
        case Binding::Event::Kind::Failed:
            failures.add(failed.emitCollecting(Failure{.code = event.failure, .message = FailureHint::append(event.data, failureHint)}));
            break;
        case Binding::Event::Kind::Closed:
            state = State::Closed;
            failures.add(closed.emitCollecting());
            dropListeners();
            break;
        }

        if (state == State::Closed) {
            break;
        }
    }

    // The bytes that the socket sent leave the count only here, so a frame sees the count fall between its pumps and never while its code runs.
    bufferedAmount = binding->waiting;
    const bool delivered = !events.empty() || state != before;
    events.clear();
    failures.raise();
    return delivered;
}

void UdpSocket::detach() noexcept {
    closeRequested = true;
    finish(*binding);
    binding->events.clear();
    state = State::Closed;
}

void UdpSocket::dropListeners() noexcept {
    opened.clear();
    received.clear();
    failed.clear();
    closed.clear();
}

} // namespace haylen::net
