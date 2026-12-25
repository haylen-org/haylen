#include "net/quic/Http3Connection.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>
#include <utility>

#include "net/quic/QuicVarint.hpp"

namespace haylen::net {

Http3Connection::Http3Connection(Role value, Listener& owner) : role(value), listener(owner) {}

Http3Connection::~Http3Connection() = default;

std::unique_ptr<Http3Connection> Http3Connection::connect(const QuicTls& tls, std::string_view serverName, const NetworkAddress& address, int port, Request request, Listener& listener) {
    std::unique_ptr<Http3Connection> http(new Http3Connection(Role::Client, listener));
    http->request = std::move(request);
    http->quic = QuicConnection::connect(tls, serverName, address, port, *http);
    return http;
}

std::unique_ptr<Http3Connection> Http3Connection::accept(const QuicTls& tls, const NetworkAddress& address, int port, std::span<const std::byte> datagram, Listener& listener, QuicConnection::Routes& routes, const ngtcp2_cid* confirmed) {
    std::unique_ptr<Http3Connection> http(new Http3Connection(Role::Server, listener));
    http->quic = QuicConnection::accept(tls, address, port, datagram, *http, routes, confirmed);
    if (!http->quic) {
        return nullptr;
    }

    return http;
}

bool Http3Connection::isUnidirectional(std::int64_t stream) noexcept {
    return (stream & 0x2) != 0;
}

// The lowest bit of a stream ID names the side that opened it, 0 for a client.
bool Http3Connection::isLocal(std::int64_t stream, Role side) noexcept {
    const bool openedByClient = (stream & 0x1) == 0;
    return openedByClient == (side == Role::Client);
}

Http3Connection::Fields Http3Connection::readFields(const std::vector<Qpack::Field>& section) noexcept {
    Fields read;
    for (const Qpack::Field& field : section) {
        if (field.name == ":method") {
            read.method = field.value;
        } else if (field.name == ":protocol") {
            read.protocol = field.value;
        } else if (field.name == ":scheme") {
            read.scheme = field.value;
        } else if (field.name == ":authority") {
            read.authority = field.value;
        } else if (field.name == ":path") {
            read.path = field.value;
        } else if (field.name == ":status") {
            read.status = field.value;
        } else if (field.name == "sec-webtransport-http3-draft02") {
            read.draft02 = true;
        }
    }

    return read;
}

// Each side sends its settings first, the client before the request that waits for the settings of the server, which alone offers the extended CONNECT. The settings name no limits of WebTransport itself, so the windows of QUIC alone bound the one session of the connection.
void Http3Connection::opened() {
    const std::int64_t control = quic->openStream(false);
    if (control < 0) {
        fail(Http3Wire::kStreamCreationError, "The other side allows no stream for the settings of HTTP/3.");
        return;
    }

    const Http3Wire::Settings settings{
        .maxFieldSectionSize = kMaxFieldSectionSize,
        .enableConnectProtocol = role == Role::Server,
        .datagrams = true,
        .webTransportEnabled = true,
        .webTransportMaxSessions = 1,
        .enableWebTransport = true,
    };
    buffer.clear();
    Http3Wire::writeStreamType(buffer, Http3Wire::kControlStream);
    Http3Wire::writeSettings(buffer, settings);
    quic->writeStream(control, buffer);
}

// Bytes that break HTTP/3, QPACK or the forms of WebTransport end the connection with the error code of their problem.
void Http3Connection::streamData(std::int64_t stream, std::span<const std::byte> data, bool finished) {
    if (phase == Phase::Ended) {
        return;
    }

    try {
        if (const auto found = streams.find(stream); found != streams.end()) {
            hearSessionStream(stream, found->second, data, finished);
        } else if (role == Role::Client && stream == session) {
            sessionFrames->append(data);
            readResponse(*sessionFrames);
        } else if (!isLocal(stream, role)) {
            Incoming& arrival = incoming[stream];
            arrival.finished = finished;
            readIncoming(stream, arrival, data);
        }
    } catch (const Http3Wire::Error& error) {
        fail(error.getCode(), "The other side broke the form of HTTP/3.");
    } catch (const Qpack::Error&) {
        fail(Qpack::kDecompressionFailed, "The other side sent fields of HTTP/3 that do not decode.");
    } catch (const WebTransportWire::Error&) {
        fail(Http3Wire::kMessageError, "The other side broke the form of WebTransport.");
    }

    if (finished && stream == session) {
        end(0, "The other side ended the session.");
    }
}

void Http3Connection::readIncoming(std::int64_t stream, Incoming& arrival, std::span<const std::byte> data) {
    switch (arrival.kind) {
    case Incoming::Kind::Unknown:
        arrival.early.insert(arrival.early.end(), data.begin(), data.end());
        identify(stream, arrival);
        return;
    case Incoming::Kind::Control:
        arrival.frames->append(data);
        readControl(arrival);
        return;
    case Incoming::Kind::Request:
        arrival.frames->append(data);
        readRequest(stream, *arrival.frames);
        return;
    case Incoming::Kind::Session:
        earlyBytes += data.size();
        if (earlyBytes > kMaxEarlyBytes) {
            fail(Http3Wire::kExcessiveLoad, "The other side sent more on the streams of the session than it takes before the session opens.");
            return;
        }

        arrival.early.insert(arrival.early.end(), data.begin(), data.end());
        return;
    case Incoming::Kind::Skipped:
        return;
    }
}

// The first integer of a stream that the other side opened names its type on a unidirectional stream, and the signal of WebTransport or the first frame of a request on a bidirectional one. The streams of QPACK carry nothing that a connection without a dynamic table reads, and a stream that this side does not know is skipped without ending it, since the other side may count on it.
void Http3Connection::identify(std::int64_t stream, Incoming& arrival) {
    std::uint64_t type = 0;
    const std::size_t typeSize = QuicVarint::read(arrival.early, type);
    if (typeSize == 0) {
        return;
    }

    const bool unidirectional = isUnidirectional(stream);
    if (type == (unidirectional ? WebTransportWire::kUnidirectionalStreamType : WebTransportWire::kBidirectionalSignal)) {
        WebTransportWire::StreamHeader header;
        const WebTransportWire::StreamKind kind = unidirectional ? WebTransportWire::StreamKind::Unidirectional : WebTransportWire::StreamKind::Bidirectional;
        if (!WebTransportWire::readStreamHeader(arrival.early, kind, header)) {
            return;
        }

        arrival.early.erase(arrival.early.begin(), arrival.early.begin() + static_cast<std::ptrdiff_t>(header.size));
        holdSessionStream(stream, arrival, header.session);
        return;
    }

    if (unidirectional) {
        if (type != Http3Wire::kControlStream) {
            arrival.kind = Incoming::Kind::Skipped;
            arrival.early.clear();
            return;
        }

        if (std::exchange(peerControl, true)) {
            fail(Http3Wire::kStreamCreationError, "The other side opened a second control stream of HTTP/3.");
            return;
        }

        arrival.kind = Incoming::Kind::Control;
        arrival.frames.emplace(kMaxFrameSize);
        arrival.frames->append(std::span(arrival.early).subspan(typeSize));
        arrival.early.clear();
        readControl(arrival);
        return;
    }

    if (role == Role::Client) {
        arrival.kind = Incoming::Kind::Skipped;
        arrival.early.clear();
        quic->resetStream(stream, Http3Wire::kStreamCreationError);
        return;
    }

    arrival.kind = Incoming::Kind::Request;
    arrival.frames.emplace(kMaxFrameSize);
    arrival.frames->append(arrival.early);
    arrival.early.clear();
    readRequest(stream, *arrival.frames);
}

// The settings come first on the control stream, and the draft is the newest that both sides speak. A client needs a server that offers the extended CONNECT, while a server takes a client that says nothing of it, as every browser does. The session goes on after the other side announced that it goes away, until it ends.
void Http3Connection::readControl(Incoming& arrival) {
    Http3Wire::Frame frame;
    while (phase != Phase::Ended && arrival.frames->next(frame)) {
        if (!arrival.sawSettings) {
            if (frame.type != Http3Wire::kSettingsFrame) {
                fail(Http3Wire::kMissingSettings, "The other side sent no settings of HTTP/3 first.");
                return;
            }

            arrival.sawSettings = true;
            const Http3Wire::Settings settings = Http3Wire::readSettings(frame.payload);
            const bool connects = role == Role::Server || settings.enableConnectProtocol;
            draft = connects ? Http3Wire::chooseDraft(settings, false) : std::nullopt;
            if (!draft) {
                fail(Http3Wire::kSettingsError, "The other side does not speak WebTransport over HTTP/3.");
                return;
            }

            if (role == Role::Client) {
                sendRequest();
            }
            continue;
        }

        if (frame.type == Http3Wire::kSettingsFrame) {
            fail(Http3Wire::kFrameUnexpected, "The other side sent its settings of HTTP/3 twice.");
            return;
        }

        if (frame.type == Http3Wire::kGoawayFrame) {
            static_cast<void>(Http3Wire::readGoaway(frame.payload));
        }
    }
}

void Http3Connection::sendRequest() {
    session = quic->openStream(true);
    if (session < 0) {
        fail(Http3Wire::kStreamCreationError, "The server allows no stream for the request of the session.");
        return;
    }

    fields.clear();
    fields.push_back({.name = ":method", .value = "CONNECT"});
    fields.push_back({.name = ":protocol", .value = "webtransport"});
    fields.push_back({.name = ":scheme", .value = "https"});
    fields.push_back({.name = ":authority", .value = request.authority});
    fields.push_back({.name = ":path", .value = request.path});
    if (draft == Http3Wire::Draft::Draft02) {
        fields.push_back({.name = "sec-webtransport-http3-draft02", .value = "1"});
    }

    fields.insert(fields.end(), request.headers.begin(), request.headers.end());

    payload.clear();
    Qpack::encode(payload, fields);
    sessionFrames.emplace(kMaxFrameSize);
    writeFrame(session, Http3Wire::kHeadersFrame, payload);
    phase = Phase::Requesting;
}

// An answer of 1xx comes before the final one, and any final answer but 2xx refuses the session. After the answer, the stream carries the capsules of the session in its DATA frames.
void Http3Connection::readResponse(Http3Wire::FrameReader& frames) {
    Http3Wire::Frame frame;
    while (phase != Phase::Ended && frames.next(frame)) {
        if (phase != Phase::Requesting) {
            if (frame.type == Http3Wire::kDataFrame) {
                readCapsules(frame.payload);
            }
            continue;
        }

        if (frame.type == Http3Wire::kDataFrame) {
            fail(Http3Wire::kFrameUnexpected, "The server sent the session before its answer.");
            return;
        }

        if (frame.type != Http3Wire::kHeadersFrame) {
            continue;
        }

        Qpack::decode(frame.payload, fields, kMaxFieldSectionSize);
        const Fields answer = readFields(fields);
        if (answer.status.starts_with('1')) {
            continue;
        }

        if (answer.status.size() != 3 || !answer.status.starts_with('2')) {
            fail(Http3Wire::kRequestRejected, std::format("The server refused the WebTransport session with the status {}.", answer.status));
            return;
        }

        openSession();
    }
}

// The streams of the other side that arrived before the session opened reach the listener right after it opened, in the order of their IDs.
void Http3Connection::openSession() {
    phase = Phase::Open;
    listener.sessionOpened();
    for (auto& [stream, arrival] : incoming) {
        if (phase != Phase::Open) {
            return;
        }

        if (arrival.kind == Incoming::Kind::Session) {
            joinSessionStream(stream, arrival);
        }
    }

    std::erase_if(incoming, [](const auto& entry) { return entry.second.closed; });
}

// The first request of the connection that asks for WebTransport opens its one session, and the server refuses any other request.
void Http3Connection::readRequest(std::int64_t stream, Http3Wire::FrameReader& frames) {
    Http3Wire::Frame frame;
    while (phase != Phase::Ended && frames.next(frame)) {
        if (stream == session) {
            if (frame.type == Http3Wire::kDataFrame) {
                readCapsules(frame.payload);
            }
            continue;
        }

        if (frame.type == Http3Wire::kDataFrame) {
            fail(Http3Wire::kFrameUnexpected, "The client sent the body of a request before its fields.");
            return;
        }

        if (frame.type == Http3Wire::kHeadersFrame) {
            answerRequest(stream, frame.payload);
        }
    }
}

void Http3Connection::answerRequest(std::int64_t stream, std::span<const std::byte> section) {
    Qpack::decode(section, fields, kMaxFieldSectionSize);
    const Fields asked = readFields(fields);
    const bool webTransport = asked.method == "CONNECT" && asked.protocol == "webtransport" && asked.scheme == "https" && !asked.authority.empty() && !asked.path.empty();
    const bool draft02 = asked.draft02;
    const std::string_view status = !webTransport ? "400" : session >= 0 ? "429" : "200";

    fields.clear();
    fields.push_back({.name = ":status", .value = std::string(status)});
    if (draft02) {
        fields.push_back({.name = "sec-webtransport-http3-draft", .value = "draft02"});
    }

    payload.clear();
    Qpack::encode(payload, fields);
    const bool accepted = status == "200";
    writeFrame(stream, Http3Wire::kHeadersFrame, payload, !accepted);
    if (accepted) {
        session = stream;
        openSession();
    }
}

// A stream that arrives before the session opened waits for it, since the network may bring it before the answer or the request of the session.
void Http3Connection::holdSessionStream(std::int64_t stream, Incoming& arrival, std::uint64_t target) {
    arrival.kind = Incoming::Kind::Session;
    arrival.target = target;
    if (phase == Phase::Open) {
        joinSessionStream(stream, arrival);
        return;
    }

    earlyBytes += arrival.early.size();
}

// A stream of another session than the one of the connection is refused.
void Http3Connection::joinSessionStream(std::int64_t stream, Incoming& arrival) {
    arrival.kind = Incoming::Kind::Skipped;
    const std::vector<std::byte> early = std::move(arrival.early);
    arrival.early.clear();
    if (arrival.target != static_cast<std::uint64_t>(session)) {
        quic->resetStream(stream, Http3Wire::kRequestRejected);
        return;
    }

    const bool bidirectional = !isUnidirectional(stream);
    SessionStream& directions = streams.emplace(stream, SessionStream{.readable = true, .writable = bidirectional}).first->second;
    listener.streamOpened(stream, bidirectional);
    hearSessionStream(stream, directions, early, arrival.finished);
    if (arrival.resetCode) {
        streamReset(stream, *arrival.resetCode);
    }

    if (arrival.closed) {
        streams.erase(stream);
    }
}

// Nothing more of a stream reaches the listener once this side gave it up.
void Http3Connection::hearSessionStream(std::int64_t stream, SessionStream& directions, std::span<const std::byte> data, bool finished) {
    if (phase == Phase::Open && directions.readable && !data.empty()) {
        listener.streamData(stream, data);
    }

    if (phase == Phase::Open && directions.readable && finished) {
        directions.readable = false;
        listener.streamFinished(stream);
    }
}

// The capsule that closes the session ends it with the reason of the other side, and every other capsule, such as the one that asks to drain the session, leaves it open.
void Http3Connection::readCapsules(std::span<const std::byte> data) {
    capsules.append(data);
    WebTransportWire::Capsule capsule;
    while (phase != Phase::Ended && capsules.next(capsule)) {
        if (capsule.type == WebTransportWire::kCloseSessionCapsule) {
            const WebTransportWire::Close close = WebTransportWire::readClose(capsule.payload);
            end(close.code, close.reason.empty() ? "The other side closed the session." : close.reason);
        }
    }
}

void Http3Connection::writeFrame(std::int64_t stream, std::uint64_t type, std::span<const std::byte> bytes, bool finish) {
    buffer.clear();
    Http3Wire::writeFrame(buffer, type, bytes);
    quic->writeStream(stream, buffer, finish);
}

// The other side that gives up the stream of the request ends the session, and a stream of HTTP/3 or one that this side does not know ends in both directions. A stream of the session ends only the writing of the other side, and one that waits for the session keeps its code until the session opens.
void Http3Connection::streamReset(std::int64_t stream, std::uint64_t code) {
    if (const auto found = streams.find(stream); found != streams.end()) {
        if (std::exchange(found->second.readable, false) && phase == Phase::Open) {
            listener.streamReset(stream, WebTransportWire::fromHttp3Error(code).value_or(0));
        }

        return;
    }

    if (const auto found = incoming.find(stream); found != incoming.end() && found->second.kind == Incoming::Kind::Session) {
        found->second.resetCode = code;
        return;
    }

    quic->resetStream(stream, code);
    if (stream == session) {
        end(0, "The other side ended the session.");
    }
}

void Http3Connection::streamStopped(std::int64_t stream, std::uint64_t code) {
    if (const auto found = streams.find(stream); found != streams.end()) {
        if (std::exchange(found->second.writable, false) && phase == Phase::Open) {
            listener.streamStopped(stream, WebTransportWire::fromHttp3Error(code).value_or(0));
        }

        return;
    }

    if (stream == session) {
        end(0, "The other side ended the session.");
    }
}

// A stream that waits for the session keeps its bytes after it closed, such as a short one of the server alone.
void Http3Connection::streamClosed(std::int64_t stream) {
    if (const auto found = incoming.find(stream); found != incoming.end() && found->second.kind == Incoming::Kind::Session) {
        found->second.closed = true;
    } else {
        incoming.erase(stream);
    }

    streams.erase(stream);
    if (stream == session) {
        end(0, "The other side ended the session.");
    }
}

// A datagram of another session or one that arrives before the session opened is lost, as a datagram of the network may be.
void Http3Connection::datagramReceived(std::span<const std::byte> data) {
    if (phase != Phase::Open) {
        return;
    }

    try {
        const WebTransportWire::Datagram datagram = WebTransportWire::readDatagram(data);
        if (datagram.session == static_cast<std::uint64_t>(session)) {
            listener.sessionDatagram(datagram.payload);
        }
    } catch (const WebTransportWire::Error&) {
        fail(Http3Wire::kDatagramError, "The other side sent a datagram that breaks the form of HTTP/3 datagrams.");
    }
}

// A side that closes its session says so on the stream of the session first, so a connection that ends before that was lost.
void Http3Connection::closed(std::string_view reason) {
    lose(reason);
}

void Http3Connection::checkOpen() const {
    if (phase != Phase::Open) {
        throw std::logic_error("The WebTransport session is not open.");
    }
}

std::int64_t Http3Connection::openStream(bool bidirectional) {
    checkOpen();
    const std::int64_t stream = quic->openStream(bidirectional);
    if (stream < 0) {
        return stream;
    }

    streams.emplace(stream, SessionStream{.readable = bidirectional, .writable = true});
    buffer.clear();
    WebTransportWire::writeStreamHeader(buffer, bidirectional ? WebTransportWire::StreamKind::Bidirectional : WebTransportWire::StreamKind::Unidirectional, static_cast<std::uint64_t>(session));
    quic->writeStream(stream, buffer);
    return stream;
}

void Http3Connection::write(std::int64_t stream, std::span<const std::byte> data) {
    checkOpen();
    if (const auto found = streams.find(stream); found != streams.end() && found->second.writable) {
        quic->writeStream(stream, data);
    }
}

void Http3Connection::finish(std::int64_t stream) {
    checkOpen();
    if (const auto found = streams.find(stream); found != streams.end() && std::exchange(found->second.writable, false)) {
        quic->writeStream(stream, {}, true);
    }
}

void Http3Connection::reset(std::int64_t stream, std::uint32_t code) {
    checkOpen();
    if (const auto found = streams.find(stream); found != streams.end()) {
        found->second = {};
        quic->resetStream(stream, WebTransportWire::toHttp3Error(code));
    }
}

void Http3Connection::writeDatagram(std::span<const std::byte> data) {
    checkOpen();
    payload.clear();
    WebTransportWire::writeDatagram(payload, static_cast<std::uint64_t>(session), data);
    quic->writeDatagram(payload);
}

std::uint64_t Http3Connection::getMaxDatagramSize() const noexcept {
    if (phase != Phase::Open) {
        return 0;
    }

    const std::uint64_t room = quic->getMaxDatagramSize();
    const std::uint64_t prefix = QuicVarint::sizeOf(static_cast<std::uint64_t>(session) / 4);
    return room > prefix ? room - prefix : 0;
}

// A session that opened closes with its capsule on the stream of its request, which leaves before the close of the connection.
void Http3Connection::close(std::uint32_t code, std::string_view reason) {
    const bool open = phase == Phase::Open;
    phase = Phase::Ended;
    if (open) {
        payload.clear();
        WebTransportWire::writeClose(payload, WebTransportWire::Close{.code = code, .reason = std::string(reason)});
        writeFrame(session, Http3Wire::kDataFrame, payload, true);
    }

    quic->close(Http3Wire::kNoError, reason);
}

void Http3Connection::fail(std::uint64_t code, std::string_view reason) {
    if (phase != Phase::Ended) {
        quic->close(code, reason);
    }

    lose(reason);
}

// A session that ends before it opened never was one, so it failed.
// The end of its stream and the close of its connection answer the side that ended it, which keeps the session until it hears them.
void Http3Connection::end(std::uint32_t code, std::string_view reason) {
    if (phase != Phase::Open) {
        lose(reason);
        return;
    }

    phase = Phase::Ended;
    quic->writeStream(session, {}, true);
    quic->close(Http3Wire::kNoError, "");
    listener.sessionClosed(code, reason);
}

void Http3Connection::lose(std::string_view reason) {
    if (std::exchange(phase, Phase::Ended) != Phase::Ended) {
        listener.sessionFailed(reason);
    }
}

} // namespace haylen::net
