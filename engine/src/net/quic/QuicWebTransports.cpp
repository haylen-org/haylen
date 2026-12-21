#include "net/quic/QuicWebTransports.hpp"

#include <charconv>
#include <exception>
#include <format>
#include <stdexcept>
#include <tuple>
#include <utility>

#include "haylen/core/ContractValues.hpp"
#include "haylen/core/JobSystem.hpp"
#include "net/quic/QuicConnection.hpp"
#include "varn/socket/SocketTransport.h"

namespace haylen::net {

QuicWebTransports::QuicWebTransports() = default;

QuicWebTransports::~QuicWebTransports() = default;

void QuicWebTransports::attach(core::JobSystem& jobSystem, std::string hint) {
    jobs = &jobSystem;
    failureHint = std::move(hint);
}

platform::WebTransportConnectionClient QuicWebTransports::open(std::string_view url, std::span<const HaylenString> serverCertificateHashes, HaylenCallback events) {
    auto connection = std::make_unique<Connection>(*this, events);
    Connection& opened = *connection;
    connections.push_back(std::move(connection));
    opened.start(url, serverCertificateHashes);
    return opened.getClient();
}

// A listener may open another session while a connection reports, so the loop reaches only the connections that were there before it.
bool QuicWebTransports::pump() {
    bool reported = false;
    const std::size_t count = connections.size();
    for (std::size_t index = 0; index < count; ++index) {
        reported = connections[index]->pump() || reported;
    }

    std::erase_if(connections, [](const std::unique_ptr<Connection>& connection) { return connection->isFinished(); });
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

void QuicWebTransports::Connection::start(std::string_view url, std::span<const HaylenString> serverCertificateHashes) {
    std::vector<std::string> hashes;
    hashes.reserve(serverCertificateHashes.size());
    for (const HaylenString& hash : serverCertificateHashes) {
        hashes.emplace_back(core::ContractValues::fromC(hash));
    }

    try {
        target = readUrl(url);
        tls = QuicTls::makeClient(hashes);
    } catch (const std::exception& error) {
        fail(error.what());
        return;
    }

    if (const std::optional<QuicAddress> numeric = QuicAddress::parse(target.host)) {
        bind(*numeric);
        return;
    }

    resolve();
}

// Reads an address such as "https://play.example.com:4433/match?room=7", whose host is a name, an IPv4 address or an IPv6 address in brackets and whose port is 443 when it names none. The fragment of the address stays on this side, as a browser keeps it.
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
    auto found = [this, alive = lifetime.getLifetime()](bool ok, std::vector<std::string> addresses, const std::string&) {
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
            if (const std::optional<QuicAddress> numeric = QuicAddress::parse(text)) {
                bind(*numeric);
                return;
            }
        }
    }

    const std::string sentence = std::format("The name \"{}\" of the WebTransport server could not be found.", target.host);
    fail(transports.failureHint.empty() ? sentence : sentence + " " + transports.failureHint);
}

// The socket binds a port that the system picks, on the family of the address of the server.
void QuicWebTransports::Connection::bind(const QuicAddress& value) {
    address = value;
    state = State::Binding;
    UdpSocket::Options options;
    options.host = address.family == QuicAddress::Family::V6 ? "::" : "0.0.0.0";
    options.failureHint = transports.failureHint;
    socket = std::make_unique<UdpSocket>(*transports.jobs, std::move(options));

    // clang-format off
    std::ignore = socket->opened.connect([this] {
        connect();
    });
    std::ignore = socket->received.connect([this](std::span<const std::uint8_t> datagram, std::string_view host, int port) {
        receive(datagram, host, port);
    });
    std::ignore = socket->failed.connect([this](std::string_view text) {
        fail(text);
    });
    std::ignore = socket->closed.connect([this] {
        fail("The UDP socket of the WebTransport session closed.");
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
    } catch (const std::runtime_error& error) {
        fail(error.what());
    }
}

void QuicWebTransports::Connection::receive(std::span<const std::uint8_t> datagram, std::string_view host, int port) {
    const std::optional<QuicAddress> sender = QuicAddress::parse(host);
    if (!http || !sender) {
        return;
    }

    http->getQuic().receive(*sender, port, std::as_bytes(datagram));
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

// Bytes of a session that has not opened yet are refused, while the bytes of a session that ended are dropped, since its close already waits for its listener.
void QuicWebTransports::Connection::write(platform::WebTransportConnectionClient::Stream stream, std::span<const std::byte> data) {
    if (state == State::Ended) {
        return;
    }

    if (state != State::Open) {
        throw std::logic_error("The WebTransport session is not open yet.");
    }

    switch (stream) {
    case platform::WebTransportConnectionClient::Stream::Ordered:
        http->write(Http3Connection::Stream::Ordered, data);
        return;
    case platform::WebTransportConnectionClient::Stream::Unordered:
        http->write(Http3Connection::Stream::Unordered, data);
        return;
    case platform::WebTransportConnectionClient::Stream::Datagrams:
        http->writeDatagram(data);
        return;
    }
}

// The server hears the session close, which the next pump sends before the connection ends.
void QuicWebTransports::Connection::release() noexcept {
    released = true;
    lifetime.end();
    if (http && state != State::Ended) {
        http->close(0, "");
    }

    state = State::Ended;
}

void QuicWebTransports::Connection::sessionOpened() {
    state = State::Open;
    nextMeasure = std::chrono::steady_clock::now() + kMeasureInterval;
    add({.kind = platform::WebTransportsClient::EventKind::Opened, .maxDatagramSize = static_cast<std::uint32_t>(http->getMaxDatagramSize())}, {});
}

void QuicWebTransports::Connection::sessionData(Http3Connection::Stream stream, std::span<const std::byte> data) {
    const auto kind = stream == Http3Connection::Stream::Ordered ? platform::WebTransportConnectionClient::Stream::Ordered : platform::WebTransportConnectionClient::Stream::Unordered;
    add({.kind = platform::WebTransportsClient::EventKind::Received, .stream = kind}, data);
}

void QuicWebTransports::Connection::sessionDatagram(std::span<const std::byte> data) {
    add({.kind = platform::WebTransportsClient::EventKind::Received, .stream = platform::WebTransportConnectionClient::Stream::Datagrams}, data);
}

void QuicWebTransports::Connection::sessionClosed(std::string_view reason) {
    if (std::exchange(state, State::Ended) != State::Ended) {
        add({.kind = platform::WebTransportsClient::EventKind::Closed}, std::as_bytes(std::span(reason.data(), reason.size())));
    }
}

void QuicWebTransports::Connection::add(const Pending& event, std::span<const std::byte> data) {
    Pending stored = event;
    stored.offset = bytes.size();
    stored.size = data.size();
    bytes.insert(bytes.end(), data.begin(), data.end());
    pending.push_back(stored);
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

// The listener may release the connection while it hears an event, and then hears nothing more.
bool QuicWebTransports::Connection::deliver() {
    if (pending.empty()) {
        return false;
    }

    const std::size_t count = pending.size();
    for (std::size_t index = 0; index < count && !released; ++index) {
        const Pending& event = pending[index];
        const std::span<const std::byte> data = std::span(bytes).subspan(event.offset, event.size);
        const bool textual = event.kind == platform::WebTransportsClient::EventKind::Failed || event.kind == platform::WebTransportsClient::EventKind::Closed;
        platform::WebTransportsClient::Event reported{.kind = event.kind, .stream = event.stream, .maxDatagramSize = event.maxDatagramSize, .roundTrip = event.roundTrip};
        if (textual) {
            reported.text = std::string_view(reinterpret_cast<const char*>(data.data()), data.size());
        } else {
            reported.data = data;
        }

        const HaylenPlatformWebTransportsEvent arguments = platform::WebTransportsClient::Event::toC(reported);
        listener.invoke(arguments.header);
    }

    pending.clear();
    bytes.clear();
    return true;
}

} // namespace haylen::net
