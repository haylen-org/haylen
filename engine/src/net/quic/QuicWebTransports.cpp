#include "net/quic/QuicWebTransports.hpp"

#include <charconv>
#include <exception>
#include <format>
#include <stdexcept>
#include <tuple>
#include <utility>

#include "haylen/core/ContractValues.hpp"
#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/FailureList.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/net/Failure.hpp"
#include "net/quic/QuicConnection.hpp"
#include "varn/socket/SocketTransport.h"

namespace haylen::net {

QuicWebTransports::QuicWebTransports() = default;

QuicWebTransports::~QuicWebTransports() = default;

void QuicWebTransports::attach(core::JobSystem& jobSystem, std::string hint) {
    jobs = &jobSystem;
    failureHint = std::move(hint);
}

platform::WebTransportConnectionClient QuicWebTransports::open(const platform::WebTransportsClient::Request& request, HaylenCallback events) {
    auto connection = std::make_unique<Connection>(*this, events);
    Connection& opened = *connection;
    connections.push_back(std::move(connection));
    opened.start(request);
    return opened.getClient();
}

// A listener may open another session while a connection reports, so the loop reaches only the connections that were there before it.
bool QuicWebTransports::pump() {
    bool reported = false;
    core::FailureList failures;
    const std::size_t count = connections.size();
    for (std::size_t index = 0; index < count; ++index) {
        failures.attempt([&] { reported = connections[index]->pump() || reported; });
    }

    std::erase_if(connections, [](const std::unique_ptr<Connection>& connection) { return connection->isFinished(); });
    failures.raise();
    return reported;
}

void QuicWebTransports::flush() {
    for (const std::unique_ptr<Connection>& connection : connections) {
        connection->flush();
    }
}

void QuicWebTransports::detach() noexcept {
    for (const std::unique_ptr<Connection>& connection : connections) {
        connection->detach();
    }

    connections.clear();
}

QuicWebTransports::Connection::Connection(QuicWebTransports& owner, HaylenCallback events) : transports(owner), listener(events) {}

QuicWebTransports::Connection::~Connection() = default;

void QuicWebTransports::Connection::start(const platform::WebTransportsClient::Request& request) {
    keepAlive = request.keepAlive;
    std::vector<std::string> hashes;
    hashes.reserve(request.serverCertificateHashes.size());
    for (const HaylenString& hash : request.serverCertificateHashes) {
        hashes.emplace_back(core::ContractValues::fromC(hash));
    }

    try {
        target = readUrl(request.url);
        for (const HaylenPlatformWebTransportsHeader& header : request.headers) {
            const platform::WebTransportsClient::Header read = platform::WebTransportsClient::Header::fromC(header);
            target.request.headers.push_back({.name = std::string(read.name), .value = std::string(read.value)});
        }

        tls = QuicTls::makeClient(hashes);
    } catch (const std::exception& error) {
        fail(core::ExceptionText::describe(error));
        return;
    }

    if (const std::optional<NetworkAddress> numeric = NetworkAddress::parse(target.host)) {
        bind(*numeric);
        return;
    }

    resolve();
}

// Reads an address such as `https://play.example.com:4433/match?room=7`, whose host is a name, an IPv4 address or an IPv6 address in brackets and whose port is 443 when it names none. The fragment of the address stays on this side, as a browser keeps it.
QuicWebTransports::Connection::Target QuicWebTransports::Connection::readUrl(std::string_view url) {
    constexpr std::string_view scheme = "https://";
    if (!url.starts_with(scheme)) {
        throw std::invalid_argument(std::format("The WebTransport address \"{}\" does not start with \"https://\".", url));
    }

    const std::string_view rest = url.substr(scheme.size());
    const std::size_t pathStart = rest.find_first_of("/?#");
    const std::string_view authority = rest.substr(0, pathStart);
    std::string_view path = pathStart == std::string_view::npos ? std::string_view{} : rest.substr(pathStart);
    path = path.substr(0, path.find('#'));
    if (authority.find('@') != std::string_view::npos) {
        throw std::invalid_argument(std::format("The WebTransport address \"{}\" names a user, which WebTransport does not take.", url));
    }

    Target read;
    read.port = kDefaultPort;
    if (authority.starts_with('[')) {
        const std::size_t close = authority.find(']');
        if (close == std::string_view::npos) {
            throw std::invalid_argument(std::format("The WebTransport address \"{}\" opens an IPv6 address with \"[\" and does not close it with \"]\".", url));
        }

        read.host = authority.substr(1, close - 1);
        const std::string_view after = authority.substr(close + 1);
        if (!after.empty() && !after.starts_with(':')) {
            throw std::invalid_argument(std::format("The WebTransport address \"{}\" has text after its IPv6 address that is no port.", url));
        }

        if (!after.empty()) {
            read.port = readPort(after.substr(1), url);
        }
    } else {
        const std::size_t colon = authority.find(':');
        read.host = authority.substr(0, colon);
        if (colon != std::string_view::npos) {
            read.port = readPort(authority.substr(colon + 1), url);
        }
    }

    if (read.host.empty()) {
        throw std::invalid_argument(std::format("The WebTransport address \"{}\" names no host.", url));
    }

    read.request.authority = authority;
    read.request.path = path.empty() || path.starts_with('?') ? "/" + std::string(path) : std::string(path);
    return read;
}

int QuicWebTransports::Connection::readPort(std::string_view text, std::string_view url) {
    int port = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), port);
    if (error != std::errc{} || end != text.data() + text.size() || port < 1 || port > kMaxPort) {
        throw std::invalid_argument(std::format("The WebTransport address \"{}\" names a port that is not from 1 to 65535.", url));
    }

    return port;
}

// The name resolves on the event loop of the engine, and the end of the lifetime of the connection keeps the answer from reaching a connection that is gone.
void QuicWebTransports::Connection::resolve() {
    // clang-format off
    auto found = [this, alive = lifetime.getLifetime()](bool ok, std::vector<std::string> addresses, const varn::socket::Error&) {
        if (!alive.isEnded()) {
            hearResolved(ok, addresses);
        }
    };
    // clang-format on
    varn::socket::SocketTransport::resolveAsync(transports.jobs->getScheduler(), target.host, std::move(found));
}

// The first address that the name resolves to carries the session, as a browser takes it.
void QuicWebTransports::Connection::hearResolved(bool found, const std::vector<std::string>& addresses) {
    if (state != State::Resolving) {
        return;
    }

    if (found) {
        for (const std::string& text : addresses) {
            if (const std::optional<NetworkAddress> numeric = NetworkAddress::parse(text)) {
                bind(*numeric);
                return;
            }
        }
    }

    const std::string sentence = std::format("The name \"{}\" of the WebTransport server could not be found.", target.host);
    fail(transports.failureHint.empty() ? sentence : sentence + " " + transports.failureHint);
}

// The socket binds a port that the system picks, on the family of the address of the server. A datagram that the system refuses, such as while a phone changes its network, is lost as one that the network loses, so only the end of the socket ends the session, with the last reason that it told.
void QuicWebTransports::Connection::bind(const NetworkAddress& value) {
    address = value;
    state = State::Binding;
    UdpSocket::Options options;
    options.host = address.family == NetworkAddress::Family::V6 ? "::" : "0.0.0.0";
    options.failureHint = transports.failureHint;
    socket = std::make_unique<UdpSocket>(*transports.jobs, std::move(options));

    // clang-format off
    std::ignore = socket->opened.connect([this] {
        connect();
    });
    std::ignore = socket->received.connect([this](std::span<const std::uint8_t> datagram, std::string_view host, int port) {
        receive(datagram, host, port);
    });
    std::ignore = socket->failed.connect([this](const Failure& failure) {
        socketFailure = failure.message;
    });
    std::ignore = socket->closed.connect([this] {
        fail(socketFailure);
    });
    // clang-format on
}

void QuicWebTransports::Connection::connect() {
    if (state != State::Binding) {
        return;
    }

    state = State::Connecting;
    try {
        http = Http3Connection::connect(*tls, target.host, address, target.port, target.request, *this);
        http->getQuic().setKeepAlive(keepAlive);
    } catch (const std::runtime_error& error) {
        fail(error.what());
    }
}

void QuicWebTransports::Connection::receive(std::span<const std::uint8_t> datagram, std::string_view host, int port) {
    const std::optional<NetworkAddress> sender = NetworkAddress::parse(host);
    if (!http || !sender) {
        return;
    }

    http->getQuic().receive(*sender, port, std::as_bytes(datagram));
    checkTrust();
}

// The system answers whether it trusts the certificate of the server on the I/O pool, while the handshake waits and the frames go on.
void QuicWebTransports::Connection::checkTrust() {
    std::function<void()> work = http->getQuic().takeTrustWork();
    if (!work) {
        return;
    }

    // clang-format off
    std::ignore = transports.jobs->run(std::move(work), [this](const core::Result<void>&) {
        http->getQuic().resumeHandshake();
    }, {.owner = lifetime.getLifetime(), .pool = core::JobSystem::Pool::Io});
    // clang-format on
}

void QuicWebTransports::Connection::send(std::string_view host, int port, std::span<const std::byte> packet) {
    if (socket && socket->getState() == UdpSocket::State::Open) {
        socket->send(host, port, std::span(reinterpret_cast<const std::uint8_t*>(packet.data()), packet.size()));
    }
}

// A released connection sends its close once and then lets its socket send what waits and end.
bool QuicWebTransports::Connection::pump() {
    if (socket) {
        socket->pump();
    }

    flush();
    if (released) {
        if (socket) {
            socket->dropListeners();
            socket->close();
        }

        finished = true;
        return false;
    }

    measure();
    return deliver();
}

void QuicWebTransports::Connection::flush() {
    if (!http) {
        return;
    }

    // clang-format off
    http->getQuic().flush([this](std::string_view host, int port, std::span<const std::byte> packet) {
        send(host, port, packet);
    });
    // clang-format on
    if (socket) {
        socket->flush();
    }
}

void QuicWebTransports::Connection::measure() {
    const auto now = std::chrono::steady_clock::now();
    if (state != State::Open || now < nextMeasure) {
        return;
    }

    nextMeasure = now + kMeasureInterval;
    add({.kind = platform::WebTransportsClient::EventKind::Measured, .roundTrip = http->getQuic().getRoundTrip()}, {});
}

void QuicWebTransports::Connection::detach() noexcept {
    lifetime.end();
    if (socket) {
        socket->dropListeners();
        socket->detach();
    }
}

bool QuicWebTransports::Connection::canWrite() const {
    if (state != State::Open && state != State::Ended) {
        throw Failure::makeError(Failure::Code::NotOpen, "The WebTransport session is not open yet.");
    }

    return state == State::Open;
}

std::int64_t QuicWebTransports::Connection::openStream(const platform::WebTransportConnectionClient::StreamOptions& options) {
    const std::int64_t stream = canWrite() ? http->openStream(options.bidirectional) : -1;
    if (stream < 0) {
        throw state == State::Open ? Failure::makeError(Failure::Code::Busy, "The WebTransport server allows no more streams at once.") : Failure::makeError(Failure::Code::NotOpen, "The WebTransport session ended.");
    }

    return stream;
}

void QuicWebTransports::Connection::write(std::int64_t stream, std::span<const std::byte> data) {
    if (canWrite()) {
        http->write(stream, data);
    }
}

void QuicWebTransports::Connection::finishStream(std::int64_t stream) {
    if (canWrite()) {
        http->finish(stream);
    }
}

// The events of the stream that wait for their listener go with it.
void QuicWebTransports::Connection::resetStream(std::int64_t stream, std::uint32_t errorCode) {
    if (!canWrite()) {
        return;
    }

    http->reset(stream, errorCode);
    for (Events* events : {&waiting, &delivering}) {
        for (Pending& event : events->list) {
            event.dropped = event.dropped || event.stream == stream;
        }
    }
}

void QuicWebTransports::Connection::sendDatagram(std::span<const std::byte> data) {
    if (canWrite()) {
        http->writeDatagram(data);
    }
}

std::uint64_t QuicWebTransports::Connection::getBufferedAmount() noexcept {
    return http && state == State::Open ? http->getQuic().getBufferedAmount() : 0;
}

// The server hears the session close, which the next flush sends.
void QuicWebTransports::Connection::close(std::uint32_t errorCode, std::string_view reason) noexcept {
    silenced = true;
    lifetime.end();
    if (http && state != State::Ended) {
        http->close(errorCode, reason);
    }

    state = State::Ended;
}

// The close leaves before the connection ends, which the next pump does.
void QuicWebTransports::Connection::release() noexcept {
    close(0, "");
    released = true;
}

void QuicWebTransports::Connection::sessionOpened() {
    state = State::Open;
    nextMeasure = std::chrono::steady_clock::now() + kMeasureInterval;
    add({.kind = platform::WebTransportsClient::EventKind::Opened, .maxDatagramSize = static_cast<std::uint32_t>(http->getMaxDatagramSize())}, {});
}

void QuicWebTransports::Connection::streamOpened(std::int64_t stream, bool bidirectional) {
    add({.kind = platform::WebTransportsClient::EventKind::StreamOpened, .stream = stream, .bidirectional = bidirectional}, {});
}

void QuicWebTransports::Connection::streamData(std::int64_t stream, std::span<const std::byte> data) {
    add({.kind = platform::WebTransportsClient::EventKind::Received, .stream = stream}, data);
}

void QuicWebTransports::Connection::streamFinished(std::int64_t stream) {
    add({.kind = platform::WebTransportsClient::EventKind::Finished, .stream = stream}, {});
}

void QuicWebTransports::Connection::streamReset(std::int64_t stream, std::uint32_t code) {
    add({.kind = platform::WebTransportsClient::EventKind::Reset, .stream = stream, .closeCode = code}, {});
}

void QuicWebTransports::Connection::streamStopped(std::int64_t stream, std::uint32_t code) {
    add({.kind = platform::WebTransportsClient::EventKind::Stopped, .stream = stream, .closeCode = code}, {});
}

void QuicWebTransports::Connection::sessionDatagram(std::span<const std::byte> data) {
    add({.kind = platform::WebTransportsClient::EventKind::Datagram}, data);
}

void QuicWebTransports::Connection::sessionClosed(std::uint32_t code, std::string_view reason) {
    if (std::exchange(state, State::Ended) != State::Ended) {
        add({.kind = platform::WebTransportsClient::EventKind::Closed, .closeCode = code}, std::as_bytes(std::span(reason.data(), reason.size())));
    }
}

void QuicWebTransports::Connection::sessionFailed(std::string_view reason) {
    fail(reason);
}

void QuicWebTransports::Connection::add(const Pending& event, std::span<const std::byte> data) {
    Pending stored = event;
    stored.offset = waiting.bytes.size();
    stored.size = data.size();
    waiting.bytes.insert(waiting.bytes.end(), data.begin(), data.end());
    waiting.list.push_back(stored);
}

// A failure tells its sentence and then the end of the session, as the page tells them.
void QuicWebTransports::Connection::fail(std::string_view reason) {
    if (std::exchange(state, State::Ended) == State::Ended) {
        return;
    }

    const std::span<const std::byte> text = std::as_bytes(std::span(reason.data(), reason.size()));
    add({.kind = platform::WebTransportsClient::EventKind::Failed}, text);
    add({.kind = platform::WebTransportsClient::EventKind::Closed}, text);
    if (http) {
        http->close(0, reason);
    }
}

// The listener may close or release the connection while it hears an event, and then hears nothing more, and what its calls add waits for the next delivery.
bool QuicWebTransports::Connection::deliver() {
    std::swap(waiting, delivering);
    const bool heard = !delivering.list.empty();
    core::FailureList failures;
    for (std::size_t index = 0; index < delivering.list.size() && !silenced; ++index) {
        const Pending& event = delivering.list[index];
        if (event.dropped) {
            continue;
        }

        const std::span<const std::byte> data = std::span(delivering.bytes).subspan(event.offset, event.size);
        const bool textual = event.kind == platform::WebTransportsClient::EventKind::Failed || event.kind == platform::WebTransportsClient::EventKind::Closed;
        platform::WebTransportsClient::Event reported{.kind = event.kind, .stream = event.stream, .bidirectional = event.bidirectional, .closeCode = event.closeCode, .maxDatagramSize = event.maxDatagramSize, .roundTrip = event.roundTrip};
        if (textual) {
            reported.message = std::string_view(reinterpret_cast<const char*>(data.data()), data.size());
        } else {
            reported.data = data;
        }

        if (event.kind == platform::WebTransportsClient::EventKind::Failed) {
            reported.code = "failed";
        }

        const HaylenPlatformWebTransportsEvent arguments = platform::WebTransportsClient::Event::toC(reported);
        failures.attempt([&] { listener.invoke(arguments.header); });
    }

    delivering.list.clear();
    delivering.bytes.clear();
    failures.raise();
    return heard;
}

} // namespace haylen::net
